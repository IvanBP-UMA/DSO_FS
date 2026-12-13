#ifndef _DATABLOCK_UTILS_H_
#define _DATABLOCK_UTILS_H_

#include "disk_access.h"

// Get datablock by its index idx.
// If found *datablock points to datablock, else *datablock points to NULL
void get_datablock_by_idx(myfs_context *context, uint32_t idx, uint8_t **datablock);

// Get free datablock for inode inod. Allocates it to pointer in inode inod
// *datablock points to new datablock, unless the was no free datablock left or inode had already allocated its pointers. Then *datablock points to NULL
void get_free_datablock(myfs_context *context, inode *inod, uint8_t **datablock);

// Mark datablock index idx as free
void free_datablock(myfs_context *context, uint32_t idx);

#endif