#include "disk_access.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>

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

// Helper function to get the dentry object we are currently searching for
int current_path_dentry(char *dst, const char *src){
    int i = 0;
    while (i<MAX_NAME_LENGTH && src[i] != 0 && src[i] != '/'){
        dst[i] = src[i];
        i++;
    }

    // We've reached the MAX_NAME_LENGTH without finding '/' or string terminator
    // Dentry name is longer that permitted
    if (i==MAX_NAME_LENGTH){
        return 1;
    }

    dst[i] = 0;
    return 0;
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
        char dentry_search[MAX_NAME_LENGTH];

        if (current_path_dentry(dentry_search, path)){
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
                if (*new_path == '/') new_path++;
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