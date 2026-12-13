#ifndef _INODE_UTILS_H_
#define _INODE_UTILS_H_

#include "disk_access.h"

// Get inode by its index idx
// If found *inod points to inode, else, it points to NULL
void get_inode_by_idx(myfs_context *context, int idx, inode **inod);

// Get root dir inode
// *inod points to root dir inode. Should never fail
void get_rootdir_inode(myfs_context *context, inode **inod);

// Get free inode
// Return free inode index, unless there are no free inodes left, then it returns 0 and *inod points to NULL
uint32_t get_free_inode(myfs_context *context, inode **inod);

// Mark inode inod at index idx as free
// Inode inod is modified so that it seems empty
void free_inode(myfs_context *context, inode *inod, uint32_t idx);

#endif