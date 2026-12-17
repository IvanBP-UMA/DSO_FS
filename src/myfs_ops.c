#include "myfs_ops.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#include "disk_access.h"
#include "utils/inode_utils.h"

int myfs_getattr(const char *path, struct stat *stbuf){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    memset(stbuf, 0, sizeof(struct stat));

    inode *inod;
    if (!get_inode_by_path(context, path, &inod)) return -ENOENT;

    stbuf->st_mode = inod->inode_mode;
    stbuf->st_nlink = inod->inode_link_count;
    stbuf->st_uid = inod->inode_uid;
    stbuf->st_gid = inod->inode_gid;
    stbuf->st_atim = inod->inode_atime;
    stbuf->st_mtim = inod->inode_mtime;
    stbuf->st_ctim = inod->inode_ctime;
    stbuf->st_size = inod->file_size;
    stbuf->st_blocks = inod->allocated_blocks;

    return 0;
}

int myfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    if (!get_inode_by_path(context, path, &inod)) return -ENOENT;
    if (!(S_ISDIR(inod->inode_mode))) return -ENOENT;

    dentry *dent;
    int i = 0;
    get_dentry(context, inod, i, &dent);

    while(dent != NULL){
        if (filler(buf, dent->name, NULL, 0) != 0) return -ENOMEM;
        i++;
        get_dentry(context, inod, i, &dent);
    }

    return 0;
}

int myfs_open(const char *path, struct fuse_file_info *fi){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    uint32_t inode_idx = get_inode_by_path(context, path, &inod);
    if (inode_idx == 0) return -ENOENT;
    if(!S_ISREG(inod->inode_mode)) return -EISDIR;

    int mode = fi->flags & O_ACCMODE;
    if(fuse_get_context()->uid == inod->inode_uid){
        switch(mode){
            case O_RDONLY:  if(!(inod->inode_mode & S_IRUSR)) return -EACCES;
                            break;
            case O_WRONLY:  if(!(inod->inode_mode & S_IWUSR)) return -EACCES;
                            break;
            case O_RDWR:    if(!(inod->inode_mode & S_IWUSR) || !(inod->inode_mode & S_IRUSR)) return -EACCES;
                            break;
            default:    return -EINVAL;
        }
    }else if(fuse_get_context()->gid == inod->inode_gid){
        switch(mode){
            case O_RDONLY:  if(!(inod->inode_mode & S_IRGRP)) return -EACCES;
                            break;
            case O_WRONLY:  if(!(inod->inode_mode & S_IWGRP)) return -EACCES;
                            break;
            case O_RDWR:    if(!(inod->inode_mode & S_IWGRP) || !(inod->inode_mode & S_IRGRP)) return -EACCES;
                            break;
            default:    return -EINVAL;
        }
    }else{
        switch(mode){
            case O_RDONLY:  if(!(inod->inode_mode & S_IROTH)) return -EACCES;
                            break;
            case O_WRONLY:  if(!(inod->inode_mode & S_IWOTH)) return -EACCES;
                            break;
            case O_RDWR:    if(!(inod->inode_mode & S_IWOTH) || !(inod->inode_mode & S_IROTH)) return -EACCES;
                            break;
            default:    return -EINVAL;
        }
    }
    fi->fh = inode_idx;
    return 0;
}

int myfs_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod = NULL;
    get_inode_by_idx(context, fi->fh, &inod);
    if(inod == NULL) return -ENOENT;
    if(!S_ISREG(inod->inode_mode)) return -EISDIR;
    if(offset< 0) return -EINVAL;
    if(offset>=inod->file_size) return 0;
    if(size>(inod->file_size - offset)) size = inod->file_size - offset;
    return read_file(context, inod, size, offset, buf);
}

int myfs_write(const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod = NULL;
    get_inode_by_idx(context, fi->fh, &inod);
    if(inod == NULL) return -ENOENT;
    if(!S_ISREG(inod->inode_mode)) return -EISDIR;
    if(offset< 0) return -EINVAL;
    if(size == 0) return 0;
    return write_file(context, inod, size, offset, buf);
}

int myfs_create(const char *path, mode_t mode, struct fuse_file_info *fi){
    struct fuse_context *fuse_cont = fuse_get_context();
    myfs_context *context = fuse_cont->private_data;
    
    inode *inod;

    uint32_t inode_idx = get_inode_by_path(context, path, &inod);
    if (inod == NULL){ // File doesnt exist, we have to create it
        char *modifiable_path = strdup(path);
        inode_idx = create_new_file(context, modifiable_path, mode, fuse_cont->uid, fuse_cont->gid, &inod);
        free(modifiable_path);
        if (inod == NULL){
            // File creation failed at some point
            return -ENOMEM;
        }
    }else{ // Path already exists, can't create file
        return -EEXIST;
    }
    
    fi->fh = inode_idx;
    return 0;
}

int myfs_rm(const char *path){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;

    uint32_t inode_idx = get_inode_by_path(context, path, &inod);
    if (inod == NULL){ // File doesn't exist, can't delete it
        return -ENOENT;
    }
    if (S_ISDIR(inod->inode_mode)){ // Path correspond to dir, not to regular file
        return -EISDIR;
    }

    char *modifiable_path = strdup(path);
    remove_file(context, modifiable_path, inod, inode_idx);
    free(modifiable_path);

    return 0;
}

int myfs_mkdir(const char *path, mode_t mode){
    struct fuse_context *fuse_cont = fuse_get_context();
    myfs_context *context = fuse_cont->private_data;

    inode *inod;

    get_inode_by_path(context, path, &inod);
    if (inod == NULL){ // Dir does not exist, we have to create it
        char *modifiable_path = strdup(path);
        create_new_directory(context, modifiable_path, mode, fuse_cont->uid, fuse_cont->gid, &inod);
        free(modifiable_path);
        if (inod == NULL){
            // Directory creation failed at some point
            return -ENOMEM;
        }
    }else{ // Directory already exists, can't create
        return -EEXIST;
    }

    return 0;
}

int myfs_rmdir(const char *path){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;

    if (strcmp(path, "/") == 0){ // Trying to remove root directory
        return -EBUSY;
    }

    uint32_t inode_idx = get_inode_by_path(context, path, &inod);
    if (inod == NULL){ // Directory doesn't exist, can't delete it
        return -ENOENT;
    }
    if (!S_ISDIR(inod->inode_mode)){ // Path correspond to regular file, not to dir
        return -ENOTDIR;
    }

    char *modifiable_path = strdup(path);
    int result = remove_directory(context, modifiable_path, inod, inode_idx);
    free(modifiable_path);

    return result;
}

int myfs_rename(const char *oldpath , const char *newpath){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    
    uint32_t inode_idx = get_inode_by_path(context, oldpath, &inod);
    if (inod == NULL){ // File doesn't exist, can't move it
        return -ENOENT;
    }

    char *modifiable_oldpath = strdup(oldpath);
    char *modifiable_newpath = strdup(newpath);
    int result = rename_file(context, modifiable_oldpath, inod, inode_idx, modifiable_newpath);
    free(modifiable_oldpath);
    free(modifiable_newpath);

    return result;
}

int myfs_chmod(const char *path, mode_t mode){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    get_inode_by_path(context, path, &inod);
    if(inod == NULL) return -ENOENT;
    uid_t caller_uid = fuse_get_context()->uid;
    if(caller_uid != 0 && caller_uid != inod->inode_uid)
        return -EPERM;
    inod->inode_mode = (inod->inode_mode & S_IFMT) | (mode & 07777);
    return 0;
}

int myfs_chown(const char *path, uid_t uid, gid_t gid){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    get_inode_by_path(context, path, &inod);
    uid_t caller_uid = fuse_get_context()->uid;
    if(inod == NULL) return -ENOENT;
    if(caller_uid != 0 && uid != inod->inode_uid && uid != (uid_t)-1) return -EPERM;
    if(caller_uid != 0 && caller_uid != inod->inode_uid) return -EPERM;
    if(caller_uid != 0 && gid != (gid_t)-1 && gid != inod->inode_gid && gid != fuse_get_context()->gid) return -EPERM;
    if(uid != (uid_t)-1){
        inod->inode_uid = uid;
    }
    if(gid != (gid_t)-1){
        inod->inode_gid = gid;
    }
    return 0;
}

int myfs_truncate(const char *path, off_t offset){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    get_inode_by_path(context, path, &inod);
    if(inod == NULL) return -ENOENT;
    if(!S_ISREG(inod->inode_mode)) return -EISDIR;
    return truncate_file(context, inod, offset);
}

int myfs_utimens(const char *path, const struct timespec tv[2]){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    if (!get_inode_by_path(context, path, &inod)) return -ENOENT;

    inod->inode_atime = tv[0];
    inod->inode_mtime = tv[1];
    return 0;
}

int myfs_readlink(const char *path, char *buf, size_t size){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;

    get_inode_by_path(context, path, &inod);
    if (inod == NULL){ // Symlink does not exist
        return -ENOENT;
    }
    if (!(S_ISLNK(inod->inode_mode))){ // File is not symlink
        return -ENOENT;
    }

    int read_bytes;
    read_bytes = read_file(context, inod, size - 1, 0, buf);
    if (read_bytes < 0){
        return read_bytes;
    };
    buf[read_bytes] = 0;

    return 0;
}

int myfs_symlink(const char *target, const char *linkpath){
    struct fuse_context *fuse_cont = fuse_get_context();
    myfs_context *context = fuse_cont->private_data;
    inode *inod;

    char *modifiable_linkpath = strdup(linkpath);
    int res = create_symbolic_link(context, modifiable_linkpath, fuse_cont->uid, fuse_cont->gid, target, &inod);
    free(modifiable_linkpath);

    return res;
}

int myfs_hardlink(const char *oldpath, const char *newpath){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;

    uint32_t inode_idx = get_inode_by_path(context, oldpath, &inod);
    if (inod == NULL){ // File doesn't exist, can't create hardlink to it
        return -ENOENT;
    }
    if (S_ISDIR(inod->inode_mode)){ // Path to directory, can't create hardlink to it
        return -EISDIR;
    }

    char *modifiable_path = strdup(newpath);
    int res = create_hard_link(context, modifiable_path, inode_idx);
    free(modifiable_path);
    if (!res){
        inod->inode_link_count++;
    }

    return 0;
}

int myfs_statfs(const char *path, struct statvfs *stbuf){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    memset(stbuf, 0, sizeof(struct statvfs));

    // Blocksize info
    stbuf->f_bsize = context->sb->datablock_size;
    stbuf->f_frsize = context->sb->datablock_size;

    // Datablock info
    stbuf->f_blocks = context->sb->datablock_count;
    stbuf->f_bfree = context->sb->free_datablock_count;
    stbuf->f_bavail = context->sb->free_datablock_count;

    // Inode info
    stbuf->f_files = context->sb->inode_count;
    stbuf->f_ffree = context->sb->free_inode_count;
    stbuf->f_favail = context->sb->free_inode_count;

    // ID
    stbuf->f_fsid = 777;

    return 0;
}

void myfs_destroy(void *private_data){
    myfs_context *context = (myfs_context*)private_data;
    myfs_context_destroy(context);
}