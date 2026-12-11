#include "disk_access.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>

#include "path_utils.h"
#include "bitmap_utils.h"
#include "dentry_utils.h"

int myfs_context_init(const char *backing_file, myfs_context *context){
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

void get_inode_by_idx(int idx, inode **inod, myfs_context *context){
    if ((idx < 1) || (idx >= context->sb->inode_count)){
        *inod = NULL;
    }else{
        *inod = ((inode*)context->inode_table)+idx;
    }
}

void get_rootdir_inode(inode **inod, myfs_context *context){
    get_inode_by_idx(1, inod, context);
}

void get_dentry(int idx, dentry **dent, inode *inod, myfs_context* context){
    get_dentry_by_idx(context, inod, idx, dent);
}

// Private function to recursively travel down a path
int travel_path(const char *path, inode *parent, inode **inod, myfs_context *context){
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

        get_dentry(i, &dent, parent, context);
        while (dent != NULL){
            if (strcmp(dent->name, dentry_search) == 0){
                break;
            }
            i++;
            get_dentry(i, &dent, parent, context);
        }

        if (dent != NULL){
            // Get inode associated with dentry. It will be the parent in next recursion
            get_inode_by_idx(dent->inode_idx, &parent, context);
            if (parent == NULL){
                // Dentry exists but has invalid inode_idx. Should not happen
                return 1;
            }else{
                const char *new_path = path+strlen(dentry_search);
                skip_slashes(&new_path);
                if (travel_path(new_path, parent, inod, context)){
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

void get_inode_by_path(const char *path, inode **inod, myfs_context *context){
    inode *rootdir;
    get_rootdir_inode(&rootdir, context);
    if (travel_path(path+1, rootdir, inod, context)){
        *inod = NULL;
    };
}

void create_new_file(const char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod, myfs_context *context){
    // Check valid filename
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, path, MAX_DENTRY_NAME_LENGTH)){
        *inod = NULL;
        return;
    }

    // Check existence of parentdir
    char *parentdir_path = strdup(path);
    remove_filename(parentdir_path);
    inode *parentdir;
    get_inode_by_path(parentdir_path, &parentdir, context);
    if ((parentdir == NULL) || (!(parentdir->inode_mode & S_IFDIR))){
        *inod = NULL;
        return;
    }

    // Get empty dentry pointers
    dentry *new_dentry;
    get_free_dentry(context, parentdir, &new_dentry);
    if (new_dentry == NULL){
        *inod = NULL;
        return;
    }

    // Set metadata for new file inode
    uint32_t new_inode_idx = context->sb->free_inode_idx;
    *inod = (inode*)(context->inode_table) + new_inode_idx;

    (*inod)->inode_mode = mode;
    (*inod)->inode_uid = uid;
    (*inod)->inode_gid = gid;
    (*inod)->inode_link_count = 1;

    timespec_get(&((*inod)->inode_ctime), TIME_UTC);
    timespec_get(&((*inod)->inode_atime), TIME_UTC);
    timespec_get(&((*inod)->inode_mtime), TIME_UTC);

    (*inod)->file_size = 0;
    (*inod)->allocated_blocks = 0;

    // Add new dentry to parent dir
    strcpy(new_dentry->name, filename);
    new_dentry->inode_idx = new_inode_idx;

    // Update inode bitmap
    update_inode_bitmap_use(new_inode_idx, context);
}
