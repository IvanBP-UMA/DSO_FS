#include "utils/inode_utils.h"

#include "utils/bitmap_utils.h"

void get_inode_by_idx(myfs_context *context, int idx, inode **inod){
    if ((idx < 1) || (idx >= context->sb->inode_count)){
        *inod = NULL;
    }else{
        *inod = context->inode_table + idx;
    }
}

void get_rootdir_inode(myfs_context *context, inode **inod){
    get_inode_by_idx(context, 1, inod);
}

uint32_t get_free_inode(myfs_context *context, inode **inod){
    if (!(context->sb->free_inode_count)){
        *inod = NULL;
        return 0;
    }else{
        uint32_t free_inode_idx = context->sb->free_inode_idx;
        *inod = context->inode_table + free_inode_idx;
        update_inode_bitmap_use(context, free_inode_idx);
        return free_inode_idx;
    }
}