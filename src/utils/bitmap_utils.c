#include "utils/bitmap_utils.h"

void update_inode_bitmap_use(myfs_context *context, uint32_t idx){
    // Update the bit in position idx to 1
    uint8_t *bitmap = context->inode_bitmap;
    uint8_t *bitmap_byte = bitmap + (idx/8);
    *bitmap_byte |= (1 << idx%8);

    // Find free_inode_idx for superblock. (We've used the current free_inode_idx)
    // We assume every earlier bit is already set to 1
    uint8_t found = 0;
    int i = idx/8;
    uint8_t j = idx%8;
    while (i<context->inode_bitmap_size && !found){
        while (j<8 && !found){
            if (!(bitmap[i] & (1 << j))){
                context->sb->free_inode_idx = i*8 +j;
                found = 1;
            }
            j++;
        }
        i++;
        j=0;
    }

    if (!found){
        context->sb->free_inode_idx = 0;
    }

    context->sb->free_inode_count--;
}

void update_inode_bitmap_delete(myfs_context *context, uint32_t idx){
    // Update the bit in position idx to 0
    uint8_t *bitmap = context->inode_bitmap;
    uint8_t *bitmap_byte = bitmap + (idx/8);
    *bitmap_byte &= ~(1 << idx%8);

    // Update free_inode_idx if necessary
    if (idx < context->sb->free_inode_idx){
        context->sb->free_inode_idx = idx;
    }

    context->sb->free_inode_count++;
}

void update_datablock_bitmap_use(myfs_context *context, uint32_t idx){
    // Update the bit in position idx to 1
    uint8_t *bitmap = context->datablock_bitmap;
    uint8_t *bitmap_byte = bitmap + (idx/8);
    *bitmap_byte |= (1 << idx%8);

    // Find free_datablock_idx for superblock. (We've used the current free_datablock_idx)
    // We assume every earlier bit is already set to 1
    uint8_t found = 0;
    int i = idx/8;
    uint8_t j = idx%8;
    while (i<context->datablock_bitmap_size && !found){
        while (j<8 && !found){
            if (!(bitmap[i] & (1 << j))){
                context->sb->free_datablock_idx = i*8 +j;
                found = 1;
            }
            j++;
        }
        i++;
        j=0;
    }

    if (!found){
        context->sb->free_datablock_idx = 0;
    }

    context->sb->free_datablock_count--;
}

void update_datablock_bitmap_delete(myfs_context *context, uint32_t idx){
    // Update the bit in position idx to 0
    uint8_t *bitmap = context->datablock_bitmap;
    uint8_t *bitmap_byte = bitmap + (idx/8);
    *bitmap_byte &= ~(1 << idx%8);

    // Update free_inode_idx if necessary
    if (idx < context->sb->free_datablock_idx){
        context->sb->free_datablock_idx = idx;
    }

    context->sb->free_datablock_count++;
}