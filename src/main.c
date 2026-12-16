#include <stdio.h>
#include <stdlib.h>

#include "myfs_ops.h"
#include "disk_access.h"

static struct fuse_operations myfs_ops = {
    .getattr = myfs_getattr,
    .readdir = myfs_readdir,
    .open = myfs_open,
    .read = myfs_read,
    .write = myfs_write,
    .create = myfs_create,
    .unlink = myfs_rm,
    .mkdir = myfs_mkdir,
    .rmdir = myfs_rmdir,
    .rename = myfs_rename,
    .chmod = myfs_chmod,
    .chown = myfs_chown,
    .truncate = myfs_truncate,
    .utimens = myfs_utimens,
    .readlink = myfs_readlink,
    .symlink = myfs_symlink,
    .link = myfs_hardlink,
    .statfs = myfs_statfs,
    .destroy = myfs_destroy
};

int main(int argc, char **argv){
    if ((argc < 3) || (argv[argc-2][0] == '-') || (argv[argc-1][0] == '-')){
        printf("Incorrect parameters. Usage: %s [FUSE options] <BACKING_FILE> <MOUNT_POINT>\n", argv[0]);
        exit(-1);
    }

    // Load superblock and bitmaps
    myfs_context *context = (myfs_context*)malloc(sizeof(myfs_context));
    if (myfs_context_init(context, argv[argc-2])){
        printf("Could not initialise filesystem context from backing file %s\n", argv[argc-2]);
        exit(-1);
    };

    // Remove backing files from parameters to initialise fuse
    argv[argc-2] = argv[argc-1];
    argv[argc-1] = NULL;
    argc--;

    return fuse_main(argc, argv, &myfs_ops, context);
}