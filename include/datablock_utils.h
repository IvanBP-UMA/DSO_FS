#ifndef _DATABLOCK_UTILS_H_
#define _DATABLOCK_UTILS_H_

#include "disk_access.h"

// Get datablock by its index idx.
// If found *datablock points to datablock, else *datablock points to NULL
void get_datablock_by_idx(myfs_context *context, uint32_t idx, uint8_t **datablock);

// Get free datablock for inode inod.
// If inode inod has already used all its pointers or there are no free datablocks *datablock points to NULL, else it points to new datablock
void get_free_datablock(myfs_context *context, inode *inod, uint8_t **datablock);

#endif