#ifndef _MYFS_OPS_H_
#define _MYFS_OPS_H_

#define FUSE_USE_VERSION 26
#include <fuse.h>

int myfs_getattr(const char *path, struct stat *stbuf);
int myfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi);
int myfs_open(const char *path, struct fuse_file_info *fi);
int myfs_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi);
int myfs_write(const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi);
int myfs_create(const char *path, mode_t mode, struct fuse_file_info *fi);
int myfs_rm(const char *path);
int myfs_mkdir(const char *path, mode_t mode);
int myfs_rmdir(const char *path);
int myfs_rename(const char *oldpath , const char *newpath);
int myfs_chmod(const char *path, mode_t mode);
int myfs_chown(const char *path, uid_t uid, gid_t gid);
int myfs_truncate(const char *path, off_t offset);
int myfs_utimens(const char *path, const struct timespec tv[2]);
int myfs_readlink(const char *path, char *buf, size_t size);
int myfs_symlink(const char *target, const char *linkpath);
int myfs_hardlink(const char *oldpath, const char *newpath);
int myfs_statfs(const char *path, struct statvfs *stbuf);
void myfs_destroy(void *private_data);

#endif