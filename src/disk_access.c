#include "disk_access.h"

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>

int myfs_context_init(const char * backing_file, myfs_context* context){
    int fd = open(backing_file, O_RDWR);
    if (fd == -1){
        printf("Error opening backing file at path %s\n", backing_file);
        return -1;
    }
    context->backing_file_fd = fd;
    struct stat *backing_file_stats = (struct stat*)malloc(sizeof(struct stat));
    if (fstat(fd, backing_file_stats)){
        printf("Error getting information about backing file at path %s\n", backing_file);
        return -1;
    }

    // mmap the entire backing file
    void *base = mmap(NULL, backing_file_stats->st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    context->sb = (superblock*)base;
    
    context->inode_bitmap_size = context->sb->inode_count/8;
    context->inode_bitmap = (uint8_t*)(base + context->sb->inode_bitmap_start);
    context->datablock_bitmap_size = context->sb->datablock_count/8;
    context->datablock_bitmap = (uint8_t*)(base + context->sb->datablock_bitmap_start);

    return 0;
}