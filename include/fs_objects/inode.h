#ifndef _INODE_H_
#define _INODE_H_

#include <stdint.h>
#include <time.h>
#include <sys/types.h>

#define DIRECT_POINTERS 12

typedef struct {
    mode_t inode_mode;              // Inode file type and permissions
    uid_t inode_uid;                // Inode owner user ID
    gid_t inode_gid;                // Inode owner group ID

    uint16_t inode_link_count;      // Number of hardlinks (files that share same inode)

    struct timespec inode_atime;    // Inode last access time
    struct timespec inode_mtime;    // Inode last modification time
    struct timespec inode_ctime;    // Inode creation time

    uint32_t file_size;             // Size of file associated with inode
    uint32_t allocated_blocks;      // Number of allocated blocks (Used data pointers)
    uint32_t direct_pointer[DIRECT_POINTERS];    // Direct data pointers
} inode;

void debug_print_inode(inode *inod);

#endif