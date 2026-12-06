#include "myfs_ops.h"
#include <errno.h>

int myfs_getattr(const char *path, struct stat *stats, struct fuse_file_info *fi){
    return -ENOENT;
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