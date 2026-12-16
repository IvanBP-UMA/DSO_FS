#include "disk_access.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <errno.h>

#include "utils/path_utils.h"
#include "utils/bitmap_utils.h"
#include "utils/dentry_utils.h"
#include "utils/datablock_utils.h"
#include "utils/inode_utils.h"

int myfs_context_init(myfs_context *context, const char *backing_file){
    int fd = open(backing_file, O_RDWR);
    if (fd == -1){
        printf("Error opening backing file at path %s\n", backing_file);
        return 1;
    }
    context->backing_file_fd = fd;
    struct stat *backing_file_stats = (struct stat*)malloc(sizeof(struct stat));
    if (fstat(fd, backing_file_stats)){
        printf("Error getting information about backing file at path %s\n", backing_file);
        return 1;
    }

    // mmap the entire backing file
    void *base = mmap(NULL, backing_file_stats->st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (base == MAP_FAILED){
        printf("Error mmaping backing file at path %s\n", backing_file);
        return 1;
    }
    context->sb = (superblock*)base;
    
    context->inode_bitmap_size = context->sb->inode_count/8;
    context->inode_bitmap = (uint8_t*)(base + context->sb->inode_bitmap_start);
    context->datablock_bitmap_size = context->sb->datablock_count/8;
    context->datablock_bitmap = (uint8_t*)(base + context->sb->datablock_bitmap_start);

    context->inode_table = base + context->sb->inode_table;
    context->datablock_table = base + context->sb->datablock_table;

    context->dentries_per_datablock = context->sb->datablock_size / sizeof(dentry);
    return 0;
}

void myfs_context_destroy(myfs_context *context){
    if (context == NULL){
        return;
    }

    if ((context->sb == NULL) && (context->sb != MAP_FAILED)){
        struct stat *backing_file_stats = (struct stat*)malloc(sizeof(struct stat));
        if (fstat(context->backing_file_fd, backing_file_stats)){
            printf("Error getting information about backing file\n");
            return;
        }
        if (msync(context->sb, backing_file_stats->st_size, MS_SYNC) == -1){
            printf("Error syncing all changes to backing file\n");
        }
        if (munmap(context->sb, backing_file_stats->st_size) == -1){
            printf("Error unmaping backing file\n");
        }
    }

    close(context->backing_file_fd);
    free(context);
}

// Private function to recursively travel down a path
int travel_path(myfs_context *context, const char *path, inode *parent, inode **inod, uint32_t *inod_idx){
    if (path[0] == 0){
        // We've reached the end of the path succesfully
        *inod = parent;
        return 0;
    }else{
        // Search all dentries in current directory for matching name
        int i = 0;
        dentry *dent;
        char dentry_search[MAX_DENTRY_NAME_LENGTH];

        if (current_path_dentry(dentry_search, path, MAX_DENTRY_NAME_LENGTH)){
            return 1;
        }

        get_dentry(context, parent, i, &dent);
        while (dent != NULL){
            if (strcmp(dent->name, dentry_search) == 0){
                break;
            }
            i++;
            get_dentry(context, parent, i, &dent);
        }

        if (dent != NULL){
            // Get inode associated with dentry. It will be the parent in next recursion
            get_inode_by_idx(context, dent->inode_idx, &parent);
            if (parent == NULL){
                // Dentry exists but has invalid inode_idx. Should not happen
                return 1;
            }else{
                *inod_idx = dent->inode_idx;
                const char *new_path = path+strlen(dentry_search);
                skip_slashes(&new_path);
                if (travel_path(context, new_path, parent, inod, inod_idx)){
                    // Search eventually fails, propagate 1 return value;
                    return 1;
                }else{
                    // Successful search
                    return 0;
                }
            } 
        }else {
            // Did not find dentry with same name
            return 1;
        }
    }
}

uint32_t get_inode_by_path(myfs_context *context, const char *path, inode **inod){
    inode *rootdir;
    uint32_t inod_idx;

    get_rootdir_inode(context, &rootdir);
    if (travel_path(context, path+1, rootdir, inod, &inod_idx)){
        *inod = NULL;
        return 0;
    }else{
        return inod_idx;
    }
}

void get_dentry(myfs_context *context, inode *inod, int idx, dentry **dent){
    get_dentry_by_idx(context, inod, idx, dent);
}

int read_file(myfs_context *context, inode *inod, size_t size, off_t offset, char *buf){
    if(offset< 0) return -EINVAL;
    if(offset>=inod->file_size) return 0;
    if(size>(inod->file_size - offset)) size = inod->file_size - offset;
    uint16_t block_size = context->sb->datablock_size;
    uint32_t block_index = offset / block_size;
    uint32_t block_offset = offset % block_size;
    uint8_t *datablock;
    size_t bytes_read = 0;
    size_t bytes_to_read = size;
    size_t bytes_available;
    while(bytes_read < size){
        if(block_index >= inod->allocated_blocks || block_index >= DIRECT_POINTERS) return -ENOENT;
        get_datablock_by_idx(context, inod->direct_pointer[block_index], &datablock);
        if(datablock == NULL) return -ENOENT;
        bytes_available = block_size - block_offset;
        if(bytes_to_read > bytes_available){
            memcpy(buf + bytes_read, datablock + block_offset, bytes_available);
            bytes_to_read -= bytes_available;
            bytes_read += bytes_available;
        }else{
            memcpy(buf + bytes_read, datablock + block_offset, bytes_to_read);
            bytes_read += bytes_to_read;
            bytes_to_read = 0;
        }
        block_index++;
        block_offset = 0;
    }
    return bytes_read;
}

int write_file(myfs_context *context, inode *inod, size_t size, off_t offset, const char *buf){
    uint16_t block_size = context->sb->datablock_size;
    size_t max_file_size = block_size * DIRECT_POINTERS;
    if(offset< 0) return -EINVAL;
    if(size == 0) return 0;
    if(offset > max_file_size) return -EFBIG;
    if(size >max_file_size - offset) return -EFBIG;
    uint32_t block_index = offset / block_size;
    uint32_t block_offset = offset % block_size;
    uint32_t required_blocks = (size + offset) / block_size;
    if((size+offset) % block_size > 0){
        required_blocks++;
    }
    uint8_t *datablock;
    while(inod->allocated_blocks < required_blocks){
        get_free_datablock(context, inod, &datablock);
        if(datablock == NULL) return -ENOSPC;
        memset(datablock, 0, block_size);
    }
    size_t bytes_written = 0;
    size_t bytes_to_write = size;
    size_t bytes_available;
    while(bytes_written < size){
        if(block_index >= inod->allocated_blocks || block_index >= DIRECT_POINTERS) return -ENOENT;
        get_datablock_by_idx(context, inod->direct_pointer[block_index], &datablock);
        if(datablock == NULL) return -ENOENT;
        bytes_available = block_size - block_offset;
        if(bytes_to_write > bytes_available){
            memcpy(datablock + block_offset, buf + bytes_written, bytes_available);
            bytes_to_write -= bytes_available;
            bytes_written += bytes_available;
        }else{
            memcpy(datablock + block_offset, buf + bytes_written, bytes_to_write);
            bytes_written += bytes_to_write;
            bytes_to_write = 0;
        }
        block_index++;
        block_offset = 0;
    }
    if(offset + bytes_written > inod->file_size){
        inod->file_size = offset + bytes_written;
    }
    return bytes_written;
}

uint32_t create_new_file(myfs_context *context, char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod){
    // Check valid filename
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, path, MAX_DENTRY_NAME_LENGTH)){
        *inod = NULL;
        return 0;
    }

    // Check existence of parentdir
    char *parentdir_path = path;
    remove_filename(parentdir_path);
    inode *parentdir;
    get_inode_by_path(context, parentdir_path, &parentdir);
    if ((parentdir == NULL) || (!(parentdir->inode_mode & S_IFDIR))){
        *inod = NULL;
        return 0;
    }

    // Get empty dentry pointer to add new file to parent dir
    dentry *new_dentry;
    get_free_dentry(context, parentdir, &new_dentry);
    if (new_dentry == NULL){
        *inod = NULL;
        return 0;
    }

    // Get free inode pointer for new file
    uint32_t free_inode_idx = get_free_inode(context, inod);
    if (*inod == NULL){
        return 0;
    }

    // Set inode metadata
    (*inod)->inode_mode = mode;
    (*inod)->inode_uid = uid;
    (*inod)->inode_gid = gid;
    (*inod)->inode_link_count = 1;

    timespec_get(&((*inod)->inode_ctime), TIME_UTC);
    timespec_get(&((*inod)->inode_atime), TIME_UTC);
    timespec_get(&((*inod)->inode_mtime), TIME_UTC);

    (*inod)->file_size = 0;
    (*inod)->allocated_blocks = 0;

    // Set dentry data
    strcpy(new_dentry->name, filename);
    new_dentry->inode_idx = free_inode_idx;
    return free_inode_idx;
}

int truncate_file(myfs_context *context, inode *inod, off_t offset){
    uint16_t block_size = context->sb->datablock_size;
    size_t max_file_size = block_size * DIRECT_POINTERS;
    if(offset< 0) return -EINVAL;
    if(offset == inod->file_size) return 0;
    if(offset > max_file_size) return -EFBIG;
    uint32_t required_blocks = offset / block_size;
    if(offset % block_size > 0){
        required_blocks++;
    }
    if(required_blocks > inod->allocated_blocks){
        uint32_t additional_blocks = required_blocks -  inod->allocated_blocks;
        if(additional_blocks > context->sb->free_datablock_count) return -ENOSPC;
    }
    while(inod->allocated_blocks > required_blocks){
        uint32_t last_block = inod->allocated_blocks-1;
        uint32_t disk_block = inod->direct_pointer[last_block];
        free_datablock(context, disk_block);
        inod->direct_pointer[last_block] = 0;
        inod->allocated_blocks--;
    }
    uint8_t *datablock;
    while(inod->allocated_blocks < required_blocks){
        get_free_datablock(context, inod, &datablock);
        if(datablock == NULL) return -ENOSPC;
        memset(datablock, 0, block_size);
    }
    off_t clean_offset;
    if(offset < inod->file_size){
        clean_offset = offset;
    }else{
        clean_offset = inod->file_size;
    }
    if(clean_offset % block_size != 0){
        uint32_t block_index = clean_offset / block_size;
        uint32_t block_offset = clean_offset % block_size;
        get_datablock_by_idx(context, inod->direct_pointer[block_index], &datablock);
        if(datablock == NULL) return -ENOENT;
        memset(datablock + block_offset, 0, block_size - block_offset);
    }
    inod->file_size = offset;
    return 0;
}

void remove_file(myfs_context *context, char *path, inode *inod, uint32_t inod_idx){
    // Get filename
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, path, MAX_DENTRY_NAME_LENGTH)){
        // Should never happen since filename length was checked on creation
        return;
    }

    // Check if there are hardlinks to file
    if (inod->inode_link_count == 1){ 
        // Free file datablocks
        for (int i = 0; i<inod->allocated_blocks; i++){
            free_datablock(context, inod->direct_pointer[i]);
            inod->direct_pointer[i] = 0;
        }
        // Free inode 
        free_inode(context, inod, inod_idx);
    } else {
        // Reduce link count
        inod->inode_link_count--;
    }

    // Get parentdir inode
    char *parentdir_path = path;
    remove_filename(parentdir_path);
    inode* parentdir;
    get_inode_by_path(context, parentdir_path, &parentdir);
    if (parentdir == NULL){
        // Should never happen since path correspond with existing file, parentdir must exist
        return;
    }

    // Delete dentry from parent directory
    delete_dentry(context, parentdir, filename);
}

void create_new_directory(myfs_context *context, char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod){
    // Check valid filename
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, path, MAX_DENTRY_NAME_LENGTH)){
        *inod = NULL;
        return;
    }

    // Check existence of parentdir
    char *parentdir_path = path;
    remove_filename(parentdir_path);
    inode *parentdir;
    uint32_t parentdir_idx = get_inode_by_path(context, parentdir_path, &parentdir);
    if ((parentdir == NULL) || (!(parentdir->inode_mode & S_IFDIR))){
        *inod = NULL;
        return;
    }

    // Get empty dentry pointer to add new directory to parent dir
    dentry *parentdir_new_dentry;
    get_free_dentry(context, parentdir, &parentdir_new_dentry);
    if (parentdir_new_dentry == NULL){
        *inod = NULL;
        return;
    }

    // Get free inode pointer for new directory
    uint32_t directory_inode_idx = get_free_inode(context, inod);
    if (*inod == NULL){
        return;
    }

    // Allocate one datablock for directory
    uint8_t *datablock;
    get_free_datablock(context, *inod, &datablock);
    if (datablock == NULL){
        *inod = NULL;
        return;
    }

    // Update parent directory metadata and write new dentry
    parentdir->inode_link_count++;
    parentdir_new_dentry->inode_idx = directory_inode_idx;
    strcpy(parentdir_new_dentry->name, filename);

    // Set inode metadata
    (*inod)->inode_mode = mode | S_IFDIR;
    (*inod)->inode_uid = uid;
    (*inod)->inode_gid = gid;
    (*inod)->inode_link_count = 2;
    timespec_get(&((*inod)->inode_ctime), TIME_UTC);
    timespec_get(&((*inod)->inode_atime), TIME_UTC);
    timespec_get(&((*inod)->inode_mtime), TIME_UTC);
    (*inod)->file_size = context->sb->datablock_size;
    
    // Set . and .. dentries in new datablock
    dentry *newdir_dentry = (dentry*)datablock;
    newdir_dentry->inode_idx = directory_inode_idx;
    strcpy(newdir_dentry->name, ".");
    newdir_dentry++;
    newdir_dentry->inode_idx = parentdir_idx;
    strcpy(newdir_dentry->name, "..");

}

int remove_directory(myfs_context *context, char *path, inode *dir, uint32_t dir_inode_idx){
    remove_trailing_slash(path);

    // Get directory name
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, path, MAX_DENTRY_NAME_LENGTH)){
        // Should never happen since filename length was checked on creation
        return -E2BIG;
    }

    // Check if directory is empty
    dentry *dent;
    get_dentry_by_idx(context, dir, 3, &dent);
    if (dent != NULL){
        // There is at least one dentry apart from . and ..
        return -ENOTEMPTY;
    }

    // Free directory datablock
    free_datablock(context, dir->direct_pointer[0]);

    // Free directory inode
    free_inode(context, dir, dir_inode_idx);

    // Get parentdir inode
    remove_filename(path);
    inode* parentdir;
    get_inode_by_path(context, path, &parentdir);
    if (parentdir == NULL){
        // Should never happen since path correspond with existing directory, parentdir must exist
        return -ENOENT;
    }

    // Delete dentry from parent directory
    delete_dentry(context, parentdir, filename);

    // Reduce parent directory link count
    parentdir->inode_link_count--;
    
    return 0;
}

int rename_file(myfs_context *context, char *oldpath, inode *inod, uint32_t inode_idx, char *newpath){
    // Remove trailing slashes from paths
    remove_trailing_slash(oldpath);
    remove_trailing_slash(newpath);

    // Get old file name
    char old_filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(old_filename, oldpath, MAX_DENTRY_NAME_LENGTH)){
        // Should never happen since filename length was checked on creation
        return -E2BIG;
    }

    // Get new file name
    char new_filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(new_filename, newpath, MAX_DENTRY_NAME_LENGTH)){
        // Could happen if new filename exceeds max lenght
        return -E2BIG;
    }

    // Get old parentdir inode
    remove_filename(oldpath);
    inode* old_parentdir;
    get_inode_by_path(context, oldpath, &old_parentdir);
    if (old_parentdir == NULL){
        // Should never happen since path correspond with existing directory, parentdir must exist
        return -ENOENT;
    }

    // Get new parentdir inode
    remove_filename(newpath);
    inode *new_parentdir;

    if (strcmp(oldpath, newpath) == 0){ // File is in the same directory as before, we only change names
        // Search dentry
        dentry *dent;
        get_dentry_by_name(context, old_parentdir, old_filename, &dent);
        if (dent == NULL){
            // Should not happen, dentry doesnt exist in parent directory, even if file exists
            return -ENOENT;
        }

        // Change name
        strcpy(dent->name, new_filename);

    }else{ // Have to change directories
        // Check if new parent directory exists
        get_inode_by_path(context, newpath, &new_parentdir);
        if (inod == NULL){
            return -ENOENT;
        }
        if (!(S_ISDIR(new_parentdir->inode_mode))){
            return -ENOTDIR;
        }

        // Get new dentry in new directory
        dentry *new_dent;
        get_free_dentry(context, new_parentdir, &new_dent);
        if (new_dent == NULL){
            // Could not find empty dentry in new parentdir
            return -ENOSPC;
        }

        // Remove dentry from old paren directory
        delete_dentry(context, old_parentdir, old_filename);

        // Set dentry
        new_dent->inode_idx = inode_idx;
        strcpy(new_dent->name, new_filename);

        // Adjust parentdirs link count if moving a directory
        if (S_ISDIR(inod->inode_mode)){
            old_parentdir->inode_link_count--;
            new_parentdir->inode_link_count++;
        }
    }

    return 0;
}

int create_symbolic_link(myfs_context *context, char *linkpath, uid_t uid, gid_t gid, const char *target, inode **inod){
    // Check valid filename
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, linkpath, MAX_DENTRY_NAME_LENGTH)){
        // New filename exceeds max filename size
        *inod = NULL;
        return -E2BIG;
    }

    // Get parentdir inode
    remove_filename(linkpath);
    inode* parentdir;
    get_inode_by_path(context, linkpath, &parentdir);
    if (parentdir == NULL){
        // Parent directory in symbolic link path does not exist
        *inod = NULL;
        return -ENOENT;
    }

    // Check target path length
    size_t target_len = strlen(target); 
    if (target_len + 1 > context->sb->datablock_size){ // We account for NULL terminator
        // Target path longer than datablock size
        *inod = NULL;
        return -ENAMETOOLONG;
    }

    // Get empty dentry pointer to add new file to parent dir
    dentry *new_dentry;
    get_free_dentry(context, parentdir, &new_dentry);
    if (new_dentry == NULL){
        *inod = NULL;
        return -ENOSPC;
    }

    // Get free inode pointer for new file
    uint32_t free_inode_idx = get_free_inode(context, inod);
    if (*inod == NULL){
        *inod = NULL;
        return -ENOSPC;
    }

    // Allocate datablock for new file
    uint8_t *datablock;
    get_free_datablock(context, *inod, &datablock);
    if (datablock == NULL){
        *inod = NULL;
        return -ENOSPC;
    }

    // Set inode metadata
    (*inod)->inode_mode = S_IFLNK | 0777;
    (*inod)->inode_uid = uid;
    (*inod)->inode_gid = gid;
    (*inod)->inode_link_count = 1;

    timespec_get(&((*inod)->inode_ctime), TIME_UTC);
    timespec_get(&((*inod)->inode_atime), TIME_UTC);
    timespec_get(&((*inod)->inode_mtime), TIME_UTC);

    (*inod)->file_size = target_len;

    // Set datablock contents
    memcpy(datablock, target, target_len + 1);

    // Set dentry data
    strcpy(new_dentry->name, filename);
    new_dentry->inode_idx = free_inode_idx;

    return 0;
}

int create_hard_link(myfs_context *context, char *path, uint32_t inode_idx){
    // Check valid filename
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, path, MAX_DENTRY_NAME_LENGTH)){
        // New filename exceeds max filename size
        return -E2BIG;
    }

    // Get parentdir inode
    remove_filename(path);
    inode* parentdir;
    get_inode_by_path(context, path, &parentdir);
    if (parentdir == NULL){
        // Parent directory in hardlink path does not exist
        return -ENOENT;
    }

    // Get new dentry
    dentry *dent;
    get_free_dentry(context, parentdir, &dent);
    if (dent == NULL){
        // No free dentry left
        return -ENOSPC;
    }

    // Set values of new dentry
    dent->inode_idx = inode_idx;
    strcpy(dent->name, filename);

    return 0;
}
