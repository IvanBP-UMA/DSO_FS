#include "myfs_ops.h"

static struct fuse_operations myfs_ops = {
    .getattr = myfs_getattr,
    .readdir = myfs_readdir,
    .open = myfs_open,
    .read = myfs_read,
    .write = myfs_write,
    .create = myfs_create,
    .mkdir = myfs_mkdir,
    .rmdir = myfs_rmdir
};

int main(int argc, char **argv){
    return fuse_main(argc, argv, &myfs_ops, NULL);
}