#include "utils/dentry_utils.h"

#include <sys/stat.h>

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