#ifndef _DISK_ACCESS_H_
#define _DISK_ACCESS_H_

#include <stdint.h>

#include "fs_objects/superblock.h"
#include "fs_objects/inode.h"
#include "fs_objects/dentry.h"

typedef struct {
    int backing_file_fd;
    superblock *sb;

    uint32_t inode_bitmap_size;
    uint8_t *inode_bitmap;
    uint32_t datablock_bitmap_size;
    uint8_t *datablock_bitmap;

    void *inode_table;
    void *datablock_table;

    uint16_t dentries_per_datablock;
} myfs_context;

// Initialise myfs_context_struct reading from backing file
int myfs_context_init(const char *backing_file, myfs_context *context);

// Get inode by its index. If found *inod points to inode, else, it points to NULL
void get_inode_by_idx(int idx, inode **inod, myfs_context *context);

// Make *inod point to root directory inode
void get_rootdir_inode(inode **inod, myfs_context *context);

// Get inode by its file path. If found *inod points to inode, else, it points to NULL
void get_inode_by_path(const char *path, inode **inod, myfs_context *context);

// Get dentry number idx associated to inode inod. If inod is not directory or there is no dentry number idx, *dent points to NULL
void get_dentry(int idx, dentry **dent, inode *inod, myfs_context *context);

// Create new file and point *inod to associated inode. If file cannot be created *inod points to NULL
void create_new_file(const char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod, myfs_context *context);

#endif