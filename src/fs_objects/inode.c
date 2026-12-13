#include "fs_objects/inode.h"

#include <stdio.h>

void debug_print_inode(inode *inod){
    if (inod == NULL){
        printf("NULL inode pointer\n");
    }else{
        printf("\
            inode_mode: %d\n\
            inode_uid: %d\n\
            inode_gid: %d\n\
            inode_link_count: %d\n\
            file_size: %d\n\
            allocated_blocks: %d\n\
            ", inod->inode_mode,
            inod->inode_uid,
            inod->inode_gid,
            inod->inode_link_count,
            inod->file_size,
            inod->allocated_blocks
        );
        
        for (int i = 0; i<inod->allocated_blocks; i++){
            printf("Direct pointer[%d] = %d\n", i, inod->direct_pointer[i]);
        }
    }
}