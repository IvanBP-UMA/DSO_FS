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

    inode *inode_table;
    uint8_t *datablock_table;

    uint16_t dentries_per_datablock;
} myfs_context;

// Initialise myfs_context_struct reading from backing file
int myfs_context_init(myfs_context *context, const char *backing_file);

// Get inode by its file path
// If found returns inode index and *inod points to inode, else, return 0 and *inod points to NULL
uint32_t get_inode_by_path(myfs_context *context, const char *path, inode **inod);

// Get dentry number idx associated to inode inod
// If inod is not directory or there is no dentry number idx, *dent points to NULL
void get_dentry(myfs_context *context, inode *inod, int idx, dentry **dent);

// Create new file and point *inod to associated inode
// If file cannot be created *inod points to NULL
void create_new_file(myfs_context *context, const char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod);

// Create new directory and point *inod to associated inode
// If directory cannot be created *inod points to NULL
void create_new_directory(myfs_context *context, const char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod);

#endif