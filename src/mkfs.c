#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#include "fs_objects/inode.h"
#include "fs_objects/superblock.h"
#include "fs_objects/dentry.h"

#define BACKING_FILE_PERMISSION S_IRUSR | S_IRGRP | S_IROTH | S_IWUSR
#define ROOT_DIRECTORY_MODE S_IFDIR | S_IRWXU | S_IRGRP | S_IROTH | S_IXGRP | S_IXOTH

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

    int backing_file_fd = open(argv[4], O_WRONLY | O_CREAT, BACKING_FILE_PERMISSION);
    if (backing_file_fd == -1){
        printf("Could not create backing file in path %s\n", argv[4]);
        exit(-1);
    }

    // Create the superblock object
    superblock *sb = (superblock *)malloc(sizeof(superblock));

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

    // Create root directory inode
    inode *root_inode = (inode*)malloc(sizeof(inode));

    root_inode->inode_mode = ROOT_DIRECTORY_MODE;
    root_inode->inode_uid = getuid();
    root_inode->inode_gid = getgid();

    timespec_get(&(root_inode->inode_ctime), TIME_UTC);
    timespec_get(&(root_inode->inode_mtime), TIME_UTC);
    timespec_get(&(root_inode->inode_atime), TIME_UTC);

    root_inode->inode_link_count = 2;
    root_inode->file_size = sb->datablock_size;
    root_inode->allocated_blocks = 1;
    root_inode->direct_pointer[0] = 1; // We skip datablock 0 for simplicity

    // Create root directory dentries
    dentry *current_dir = (dentry*)malloc(sizeof(dentry));
    dentry *parent_dir = (dentry*)malloc(sizeof(dentry));
    current_dir->inode_idx = 1; // We skip inode 0 for simplicity
    strcpy(current_dir->name, ".");
    parent_dir->inode_idx = 1; // .. also point to cur dir because it is root directory
    strcpy(parent_dir->name, "..");

    // Modifying superblock accordingly
    sb->free_inode_count -= 2;
    sb->free_inode_idx = 2;
    sb->free_datablock_count -= 2;
    sb->free_datablock_idx = 2;

    // Create the backing file
    uint8_t bitmap_init = 3; // 0b00000011
    ftruncate(backing_file_fd, sb->datablock_table + (sb->datablock_count * sb->datablock_size));
    if (write(backing_file_fd, sb, sizeof(superblock)) != sizeof(superblock)){
        printf("Write error. Writing superblock\n");
        exit(-1);
    } 

    lseek(backing_file_fd, sb->inode_bitmap_start, SEEK_SET);
    if (write(backing_file_fd, &bitmap_init, 1) != 1){
        printf("Write error. Writing inode bitmap\n");
        exit(-1);
    }

    lseek(backing_file_fd, sb->datablock_bitmap_start, SEEK_SET);
    if (write(backing_file_fd, &bitmap_init, 1) != 1){
        printf("Write error. Writing datablock bitmap\n");
        exit(-1);
    }

    lseek(backing_file_fd, sb->inode_table + sizeof(inode), SEEK_SET);
    if (write(backing_file_fd, root_inode, sizeof(inode)) != sizeof(inode)){
        printf("Write error. Writing root directory inode\n");
        exit(-1);
    }

    lseek(backing_file_fd, sb->datablock_table + sb->datablock_size, SEEK_SET);
    if (write(backing_file_fd, current_dir, sizeof(dentry)) != sizeof(dentry)){
        printf("Write error. Writing root directory dentry .\n");
        exit(-1);
    }
    if (write(backing_file_fd, parent_dir, sizeof(dentry)) != sizeof(dentry)){
        printf("Write error. Writing root directory dentry ..\n");
        exit(-1);
    }

    close(backing_file_fd);

    return 0;
}