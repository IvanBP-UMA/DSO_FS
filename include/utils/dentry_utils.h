#ifndef _DENTRY_UTILS_H_
#define _DENTRY_UTILS_H_

#include "disk_access.h"

// Points *dent to dentry number idx of inode dir
// If dir is not a directory or dentry number idx has not been assigned, *dent points to NULL
void get_dentry_by_idx(myfs_context *context, inode *dir, int idx, dentry **dent);

// Points *dent to dentry with name dentry_name 
// If dir is not a directory or there is no dentry with name dentry_name, *dent points to NULL
void get_dentry_by_name(myfs_context *context, inode *dir, const char *dentry_name, dentry **dent);

// Points *dent to first empty dentry for inode dir
// If dir is not a directory or there are no empty dentries for the directory, *dent points to NULL
void get_free_dentry(myfs_context *context, inode *dir, dentry **dent);

// Delete dentry with name dentry_name for directory dir
// If directory dir doesn't have a dentry called dentry_name, it does nothing
void delete_dentry(myfs_context *context, inode *dir, const char *dentry_name);

#endif