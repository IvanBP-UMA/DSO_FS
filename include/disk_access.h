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
} myfs_context;

int myfs_context_init(const char *backing_file, myfs_context *context);

void get_inode_by_idx(int idx, inode **inod, myfs_context *context);
void get_rootdir_inode(inode **inod, myfs_context *context);
void get_inode_by_path(const char *path, inode **inod, myfs_context *context);

void get_dentry(int idx, dentry *dent, inode *inod, myfs_context* context);
int get_used_blocks(inode *inod, myfs_context *context);