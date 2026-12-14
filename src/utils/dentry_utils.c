#include "utils/dentry_utils.h"

#include <sys/stat.h>
#include <string.h>

#include "utils/datablock_utils.h"

void get_dentry_by_idx(myfs_context* context, inode *dir, int idx, dentry **dent){
    if ((!(dir->inode_mode & S_IFDIR)) || (idx >= (context->dentries_per_datablock * dir->allocated_blocks))){
        *dent = NULL;
        return;
    }

    // Get datablock with dentry idx
    uint8_t pointer_idx = idx/context->dentries_per_datablock;
    uint32_t datablock_idx = dir->direct_pointer[pointer_idx];
    uint8_t *datablock;
    get_datablock_by_idx(context, datablock_idx, &datablock);
    if (datablock == NULL){
        *dent = NULL;
        return;
    }

    // Move to specific dentry within datablock
    *dent = (dentry*)datablock;
    *dent += idx % (context->dentries_per_datablock);

    // Unused dentry in allocated datablock returns NULL
    if ((*dent)->inode_idx == 0){
        *dent = NULL;
    }
    
}

void get_dentry_by_name(myfs_context *context, inode *dir, const char *dentry_name, dentry **dent){
    if (!(S_ISDIR(dir->inode_mode))){
        *dent = NULL;
        return;
    }

    // Get pointer to first allocated datablock or directory dir
    uint8_t pointer_idx = 0;
    uint32_t datablock_idx = dir->direct_pointer[pointer_idx];
    uint8_t *datablock;
    get_datablock_by_idx(context, datablock_idx, &datablock);
    if (datablock == NULL){
        // Should never happen, datablock index are verified on allocation
        *dent = NULL;
        return;
    }

    // Pointer to dentry inside datablock
    *dent = (dentry*)datablock;
    uint8_t dentry_idx = 0;

    // Iterate over dentries until there are no more dentries or we have found the correct dentry
    while (((*dent)->inode_idx != 0) && (strcmp((*dent)->name, dentry_name) != 0)){
        (*dent)++;
        dentry_idx++;

        // Once we read all dentries in datablock, move to next datablock
        if (dentry_idx == context->dentries_per_datablock){
            pointer_idx++;
            if (pointer_idx >= dir->allocated_blocks){
                // No more allocated datablocks for dir
                *dent = NULL;
                break;
            }
            datablock_idx = dir->direct_pointer[pointer_idx];
            get_datablock_by_idx(context, datablock_idx, &datablock);
            if (datablock == NULL){
                // This should never happen, datablock index are verified on allocation
                *dent = NULL;
                break;
            }
            *dent = (dentry*)datablock;
            dentry_idx = 0;
        }
    }
}

void get_free_dentry(myfs_context *context, inode *dir, dentry **dent){
    if (!(dir->inode_mode & S_IFDIR)){
        *dent = NULL;
        return;
    }

    uint32_t datablock_idx = dir->direct_pointer[dir->allocated_blocks - 1]; // Directory always have at least one allocated block
    uint8_t *datablock;
    get_datablock_by_idx(context, datablock_idx, &datablock);
    if (datablock == NULL){
        *dent = NULL;
        return;
    }

    *dent = (dentry*)datablock; // Points to beggining of last allocated datablock
    uint8_t dentry_idx = 0;

    // Iterate over datablock until we find empty dentry
    while ((*dent)->inode_idx != 0){
        (*dent)++;
        dentry_idx++;

        // If we cover the entire datablock without finding empty dentry, allocate new datablock and iterate over new one
        if (dentry_idx == context->dentries_per_datablock){
            get_free_datablock(context, dir, &datablock);
            if (datablock == NULL){
                *dent = NULL;
                break;
            }
            *dent = (dentry*)datablock;
            dentry_idx = 0;
        }
    }
    

}

void delete_dentry(myfs_context *context, inode *dir, const char *dentry_name){
    // Get pointer to first allocated datablock or directory dir
    uint8_t pointer_idx = 0;
    uint32_t datablock_idx = dir->direct_pointer[pointer_idx];
    uint8_t *datablock;
    get_datablock_by_idx(context, datablock_idx, &datablock);
    if (datablock == NULL){
        return;
    }

    // Pointer to dentry inside datablock
    dentry *dent;
    dent = (dentry*)datablock;
    uint8_t dentry_idx = 0;

    // Iterate over dentries until there are no more dentries or we have found the correct dentry
    while ((dent->inode_idx != 0) && (strcmp(dent->name, dentry_name) != 0)){
        dent++;
        dentry_idx++;

        // Once we read all dentries in datablock, move to next datablock
        if (dentry_idx == context->dentries_per_datablock){
            pointer_idx++;
            if (pointer_idx >= dir->allocated_blocks){
                // No more allocated datablocks for dir
                dent = NULL;
                break;
            }
            datablock_idx = dir->direct_pointer[pointer_idx];
            get_datablock_by_idx(context, datablock_idx, &datablock);
            if (datablock == NULL){
                // This should never happen, datablock index are verified on allocation
                dent = NULL;
                break;
            }
            dent = (dentry*)datablock;
            dentry_idx = 0;
        }
    }

    if ((dent == NULL) || (dent->inode_idx == 0)){
        // We have not found the dentry we were looking for
        return;
    }

    // New dentry pointer to keep on iterating until we find the last dentry of directory dir
    dentry *last_dent = dent;

    // We keep iterating from where we left off
    uint8_t found = 0;
    while (!found){
        last_dent++;
        dentry_idx++;

        // Once we reach empty dentry, we know previous dentry was las one of dir
        if (last_dent->inode_idx == 0){
            found = 1;
            last_dent--;
        }

        // Once we read all dentries in datablock, move to next datablock
        if (dentry_idx == context->dentries_per_datablock){
            pointer_idx++;
            if (pointer_idx >= dir->allocated_blocks){
                // No more allocated datablocks for dir
                break;
            }
            datablock_idx = dir->direct_pointer[pointer_idx];
            get_datablock_by_idx(context, datablock_idx, &datablock);
            if (datablock == NULL){
                // This should never happen, datablock index are verified on allocation
                break;
            }
            last_dent = (dentry*)datablock;
            dentry_idx = 0;
        }
    }

    // Move last dentry contents to the dentry we have deleted
    dent->inode_idx = last_dent->inode_idx;
    strcpy(dent->name, last_dent->name);

    // Zero the contents of last dentry
    memset(last_dent, 0, sizeof(dentry));

    // Deallocate block if necessary
    if (dentry_idx == 0){
        dir->allocated_blocks--;
        free_datablock(context, dir->direct_pointer[dir->allocated_blocks]);
        dir->file_size -= context->sb->datablock_size;
    }
}
