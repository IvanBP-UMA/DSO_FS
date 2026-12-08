#include "disk_access.h"

#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

int myfs_context_init(const char * backing_file, myfs_context* context){
    int fd = open(backing_file, O_RDWR);
    if (fd == -1){
        printf("Error opening backing file at path %s\n", backing_file);
        return -1;
    }
    context->backing_file_fd = fd;

    // We do an initial mapping to get the superblock and know the size of the bitmaps we'll want to map
    context->sb = (superblock*)mmap(NULL, sizeof(superblock), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (context->sb == MAP_FAILED){
        printf("Error mapping superblock to memory\n");
        return -1;
    }
    uint32_t context_size = context->sb->datablock_bitmap_start + context->sb->datablock_count/8;
    if (munmap(context->sb, sizeof(superblock)) == -1){
        printf("Error unmapping superblock\n");
        return -1;
    }

    void *base = mmap(NULL, context_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (base == MAP_FAILED){
        printf("Error mapping context (superblock and bitmaps) to memory\n");
        return -1;
    }

    context->sb = (superblock*)base;
    context->inode_bitmap_size = context->sb->inode_count/8;
    context->inode_bitmap = (uint8_t*)(base + context->sb->inode_bitmap_start);
    context->datablock_bitmap_size = context->sb->datablock_count/8;
    context->datablock_bitmap = (uint8_t*)(base + context->sb->datablock_bitmap_start);

    return 0;
}