#include "myfs_ops.h"

#include <string.h>
#include <errno.h>

#include "disk_access.h"

int myfs_getattr(const char *path, struct stat *stbuf){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    memset(stbuf, 0, sizeof(struct stat));

    inode *inod;
    if (strcmp(path, "/") == 0){
        get_rootdir_inode(&inod, context);

        stbuf->st_mode = inod->inode_mode;
        stbuf->st_nlink = inod->inode_link_count;
        stbuf->st_uid = inod->inode_uid;
        stbuf->st_gid = inod->inode_gid;
        stbuf->st_atim = inod->inode_atime;
        stbuf->st_mtim = inod->inode_mtime;
        stbuf->st_ctim = inod->inode_ctime;
        stbuf->st_size = inod->file_size;
        stbuf->st_blocks = get_used_blocks(inod, context);
    }else{
        return -ENOENT;
    }

    return 0;
}

int myfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi){
    return -ENOENT;
}

int myfs_open(const char *path, struct fuse_file_info *fi){
    return -ENOENT;
}

int myfs_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi){
    return -ENOENT;
}

int myfs_write(const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi){
    return -ENOENT;
}

int myfs_create(const char *path, mode_t mode, struct fuse_file_info *fi){
    return -ENOENT;
}

int myfs_mkdir(const char *path, mode_t mode){
    return -ENOENT;
}

int myfs_rmdir(const char *path){
    return -ENOENT;
}