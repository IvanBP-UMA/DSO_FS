#include "fs_objects/dentry.h"

#include <stdio.h>

void debug_print_dentry(dentry *dent){
    if (dent == NULL){
        printf("NULL dentry poiner");
    }else{
        printf("\
            inode_idx: %d\n\
            name: %s\n\
        ", dent->inode_idx, dent->name);
    }
}