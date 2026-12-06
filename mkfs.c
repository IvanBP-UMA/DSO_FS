#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#include "inode.h"
#include "superblock.h"

int main(int argc, char **argv){
    // Read the command line parameters for fs creation
    if (argc != 5){
        printf("Invalid parameter count: %s <LABEL> <DATA_SIZE_MBYTES> <DATA_BLOCK_SIZE> <BACKING_FILE>\n", argv[0]);
        exit(-1);
    }

    if (strlen(argv[1]) > MAX_LABEL_LENGTH){
        printf("Label %s exceeds max label length of %d\n", argv[1], MAX_LABEL_LENGTH);
        exit(-1);
    }

    uint32_t fs_size = atoi(argv[2]);
    if (!fs_size){
        printf("Invalid data size in Megabytes: %s\n", argv[2]);
        exit(-1);
    }
    fs_size *= 1048576; // We turn the MB value we received into bytes for later

    uint32_t datablock_size = atoi(argv[3]);
    if ((!datablock_size) || ((datablock_size & (datablock_size-1)) != 0)){
        printf("Invalid data block size in bytes. It must be a power of 2. Received %s\n", argv[3]);
        exit(-1);
    }

    int backing_file_fd = open(argv[4], O_WRONLY | O_CREAT, S_IRUSR | S_IRGRP | S_IROTH | S_IWUSR);
    if (backing_file_fd == -1){
        printf("Could not create backing file in path %s\n", argv[4]);
        exit(-1);
    }

    // Create the superblock object
    superblock * sb = (superblock *)malloc(sizeof(superblock));
    strcpy(sb->fs_label, argv[1]);
    sb->datablock_size = datablock_size;
    sb->datablock_count = fs_size / datablock_size;
    sb->free_datablock_count = sb->datablock_count;
    sb->inode_count = sb->datablock_count / RATIO_DATABLOCKS_INODE;
    sb->free_inode_count = sb->inode_count;

    sb->inode_bitmap_start = sizeof(superblock);
    sb->datablock_bitmap_start = sb->inode_bitmap_start + sb->inode_count/8;
    sb->inode_table = sb->datablock_bitmap_start + sb->datablock_count/8;
    sb->datablock_table = sb->inode_table + (sizeof(inode) * sb->inode_count);

    sb->free_inode_idx = 0;
    sb->free_datablock_idx = 0;

    // Create the backing file
    ftruncate(backing_file_fd, sb->datablock_table + (sb->datablock_count * sb->datablock_size));
    write(backing_file_fd, sb, sizeof(superblock));
    close(backing_file_fd);

    return 0;
}