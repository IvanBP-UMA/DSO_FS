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

    context->sb = (superblock*)mmap(NULL, sizeof(superblock), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (context->sb == MAP_FAILED){
        printf("Error mapping superblock to memory\n");
        return -1;
    }
    context->inode_bitmap = (uint8_t*)mmap(NULL, context->sb->inode_count/8, PROT_READ | PROT_WRITE, MAP_SHARED, fd, context->sb->inode_bitmap_start);
    if (context->inode_bitmap == MAP_FAILED){
        printf("Error mapping inode_bitmap to memory\n");
        return -1;
    }
    context->datablock_bitmap = (uint8_t*)mmap(NULL, context->sb->datablock_count/8, PROT_READ | PROT_WRITE, MAP_SHARED, fd, context->sb->datablock_bitmap_start);
    if (context->datablock_bitmap == MAP_FAILED){
        printf("Error mapping data block bitmap to memory\n");
        return -1;
    }

    return 0;
}