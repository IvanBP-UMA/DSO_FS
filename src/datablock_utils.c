#include "datablock_utils.h"

#include <sys/stat.h>
#include <string.h>

#include "bitmap_utils.h"

void get_datablock_by_idx(myfs_context *context, uint32_t idx, uint8_t **datablock){
    if ((idx < 1) || (idx > context->sb->datablock_count)){
        *datablock = NULL;
    }else{
        *datablock = (context->datablock_table) + (idx * context->sb->datablock_size);
    }
}

void get_free_datablock(myfs_context *context, inode *inod, uint8_t **datablock){
    if ((inod->allocated_blocks == DIRECT_POINTERS) || (!(context->sb->free_datablock_count))){
        // All pointers are already allocated
        *datablock = NULL;
        return;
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
}