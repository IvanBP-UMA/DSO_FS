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

// Destroy filesystem context and unmap backing file from memory
void myfs_context_destroy(myfs_context *context);

// Get inode by its file path
// If found returns inode index and *inod points to inode, else, return 0 and *inod points to NULL
uint32_t get_inode_by_path(myfs_context *context, const char *path, inode **inod);

// Get dentry number idx associated to inode inod
// If inod is not directory or there is no dentry number idx, *dent points to NULL
void get_dentry(myfs_context *context, inode *inod, int idx, dentry **dent);

// Read contents from file associated to inode *inod into buffer buf
// If successful returns number of bytes read, otherwise return error number
int read_file(myfs_context *context, inode *inod, size_t size, off_t offset, char *buf);

// Write contents from buffer buf into file associated to inode *inod
// If successful return number of bytes written, otherwise return error number
int write_file(myfs_context *context, inode *inod, size_t size, off_t offset, const char *buf);

// Create new file and point *inod to associated inode
// If successful, returns new file inode_idx, otherwise returns 0 and *inod points to NULL
uint32_t create_new_file(myfs_context *context, char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod);

// Truncate the size of the file
// If successful, returns 0 else return error number
int truncate_file(myfs_context *context, inode *inod, off_t offset);

// Delete file at path path
void remove_file(myfs_context *context, char *path, inode *inod, uint32_t inod_idx);

// Create new directory and point *inod to associated inode
// If directory cannot be created *inod points to NULL
void create_new_directory(myfs_context *context, char *path, mode_t mode, uid_t uid, gid_t gid, inode **inod);

// Delete empty directory
// If successful return 0. If directory is not empty, return -ENOTEMPTY
int remove_directory(myfs_context *context, char *path, inode *dir, uint32_t dir_inode_idx);

// Move file or directory from oldpath to newpath
// If succesful return 0, otherwise return error
int rename_file(myfs_context *context, char *oldpath, inode *inod, uint32_t inode_idx, char *newpath);

// Create symbolink link in path linkpath to file in path target
// If succesful return 0, otherwise return error code
int create_symbolic_link(myfs_context *context, char *linkpath, uid_t uid, gid_t gid, const char *target, inode **inod);

// Create hardlink in path path, pointing to inode with index inode_idx
// If succesful return 0, otherwise return error code
int create_hard_link(myfs_context *context, char *path, uint32_t inode_idx);

#endif