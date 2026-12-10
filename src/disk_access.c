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

int myfs_context_init(const char *backing_file, myfs_context *context){
    int fd = open(backing_file, O_RDWR);
    if (fd == -1){
        printf("Error opening backing file at path %s\n", backing_file);
        return -1;
    }
    context->backing_file_fd = fd;
    struct stat *backing_file_stats = (struct stat*)malloc(sizeof(struct stat));
    if (fstat(fd, backing_file_stats)){
        printf("Error getting information about backing file at path %s\n", backing_file);
        return -1;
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

// Private function to recursively travel down a path
int travel_path(const char *path, inode *parent, inode **inod, myfs_context *context){
    fprintf(stderr, "[TRAVEL_PATH] Currently in path %s\n", path);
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
                fprintf(stderr, "[TRAVEL_PATH] Path for next recursion %s\n", new_path);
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

void get_dentry(int idx, dentry **dent, inode *inod, myfs_context* context){
    if ((!(inod->inode_mode & S_IFDIR)) || (idx >= (context->dentries_per_datablock * inod->allocated_blocks))){
        *dent = NULL;
    }else{
        // Get datablock with dentry idx
        uint8_t pointer_idx = idx/context->dentries_per_datablock;
        uint32_t datablock_idx = inod->direct_pointer[pointer_idx];
        void *datablock = ((uint8_t*)context->datablock_table) + (datablock_idx * context->sb->datablock_size);
        *dent = (dentry*)datablock;

        // Move to specific dentry within datablock
        *dent += idx % (context->dentries_per_datablock);
    
        // Unused dentry in allocated datablock returns NULL
        if ((*dent)->inode_idx == 0){
            *dent = NULL;
        }
    }
}

int allocate_datablock(inode *inod, uint8_t **datablock, myfs_context *context){
    if (inod->allocated_blocks == DIRECT_POINTERS){
        // All pointers are already allocated
        return -1;
    }

    // Set pointer in inode
    uint32_t datablock_idx = context->sb->free_datablock_idx;
    inod->direct_pointer[inod->allocated_blocks] = datablock_idx;
    inod->allocated_blocks++;

    // Update superblock
    update_datablock_bitmap_use(datablock_idx, context);
    context->sb->free_datablock_count--;

    // Store pointer to allocated datablock
    *datablock = ((uint8_t*)context->datablock_table) + (datablock_idx * context->sb->datablock_size);

    // If new datablock is for directory inode it needs to be initialised to 0. Size must also be increased
    if (inod->inode_mode & S_IFDIR){
        memset(*datablock, 0, context->sb->datablock_size);
        inod->file_size += context->sb->datablock_size; 
    }

    return 0;
}

void get_new_dentry_pointer(dentry **dent, inode *parentdir, myfs_context *context){
    uint32_t datablock_idx = parentdir->direct_pointer[parentdir->allocated_blocks - 1]; // Directory always have at least one allocated block
    uint8_t *datablock = ((uint8_t*)context->datablock_table) + (datablock_idx * context->sb->datablock_size);

    *dent = (dentry*)datablock; // Points to beggining of last allocated datablock
    uint8_t dentry_idx = 0;

    // Iterate over datablock until we find empty dentry
    while ((*dent)->inode_idx != 0){
        (*dent)++;
        dentry_idx++;

        // If we cover the entire datablock without finding empty dentry, allocate new datablock and iterate over new one
        if (dentry_idx == context->dentries_per_datablock){
            if (allocate_datablock(parentdir, &datablock, context)){
                *dent = NULL;
                break;
            }
            *dent = (dentry*)datablock;
            dentry_idx = 0;
        }
    }

}

void create_new_file(const char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod, myfs_context *context){
    // Check valid filename and existing parent directory
    fprintf(stderr, "CHECKING FILENAME\n");
    char filename[MAX_DENTRY_NAME_LENGTH];
    if (get_filename(filename, path, MAX_DENTRY_NAME_LENGTH)){
        *inod = NULL;
        return;
    }
    fprintf(stderr, "Filename: %s", filename);
    fprintf(stderr, "CHECKING PARENTDIR EXISTENCE\n");
    char *parentdir_path = strdup(path);
    remove_filename(parentdir_path);
    fprintf(stderr, "Parent directory path: %s\n", parentdir_path);
    inode *parentdir;
    get_inode_by_path(parentdir_path, &parentdir, context);
    debug_print_inode(parentdir);
    if ((parentdir == NULL) || (!(parentdir->inode_mode & S_IFDIR))){
        *inod = NULL;
        return;
    }

    // Set metadata for new file inode
    fprintf(stderr, "SETTING METADATA FOR NEW INODE\n");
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
    fprintf(stderr, "GETTING EMPTY DENTRY FOR NEW FILE\n");
    dentry *new_dentry;
    get_new_dentry_pointer(&new_dentry, parentdir, context);
    if (new_dentry == NULL){
        *inod = NULL;
        return;
    }
    strcpy(new_dentry->name, filename);
    new_dentry->inode_idx = new_inode_idx;

    // Update inode bitmap
    fprintf(stderr, "UPDATING INODE BITMAP\n");
    update_inode_bitmap_use(new_inode_idx, context);
}
