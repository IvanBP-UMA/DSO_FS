#include <stdint.h>

#define MAX_NAME_LENGTH 64

typedef struct {
    uint32_t inode_idx;             // Associated inode index
    char name[MAX_NAME_LENGTH];     // Dentry name
} dentry;

void debug_print_dentry(dentry *dent);