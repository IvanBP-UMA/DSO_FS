#ifndef _SUPERBLOCK_H_
#define _SUPERBLOCK_H_

#include <stdint.h>

#define MAX_LABEL_LENGTH 16
#define RATIO_DATABLOCKS_INODE 4

typedef struct {
    char fs_label[MAX_LABEL_LENGTH];    // Filesystem label
    uint16_t datablock_size;            // Size of Datablock. Defined on filesystem creation

    uint32_t inode_count;               // Number of inodes
    uint32_t free_inode_count;          // Number of free inodes
    uint32_t datablock_count;           // Number of datablocks
    uint32_t free_datablock_count;      // Number of free datablocks

    uint32_t inode_bitmap_start;        // Starting address of inode bitmap
    uint32_t free_inode_idx;            // Index within inode bitmap to first 0 (free inode)
    uint32_t datablock_bitmap_start;    // Starting address of datablock bitmap
    uint32_t free_datablock_idx;        // Index within datablock bitmap to first 0 (free datablock)

    uint32_t inode_table;               // Starting address of inode table
    uint32_t datablock_table;           // Starting address of datablock table
    
} superblock;

#endif