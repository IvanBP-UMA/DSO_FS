#ifndef _DENTRY_H_
#define _DENTRY_H_

#include <stdint.h>

#define MAX_DENTRY_NAME_LENGTH 60

typedef struct {
    uint32_t inode_idx;             // Associated inode index
    char name[MAX_DENTRY_NAME_LENGTH];     // Dentry name
} dentry;

void debug_print_dentry(dentry *dent);

#endif