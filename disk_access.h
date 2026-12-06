#include "superblock.h"
#include <stdint.h>

typedef struct {
    int backing_file_fd;
    superblock *sb;
    uint8_t *inode_bitmap;
    uint8_t *datablock_bitmap;
} myfs_context;

int myfs_context_init(const char * backing_file, myfs_context* context);