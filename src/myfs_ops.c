#include "myfs_ops.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#include "disk_access.h"
#include "utils/datablock_utils.h"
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

    // A partir de aqui, encapsular en la funcion read_file
    uint16_t block_size = context->sb->datablock_size;
    uint32_t block_index = offset / block_size;
    uint32_t block_offset = offset % block_size;
    uint8_t *datablock;
    size_t bytes_read = 0;
    size_t bytes_to_read = size;
    size_t bytes_available;
    while(bytes_read < size){
        if(block_index >= inod->allocated_blocks || block_index >= DIRECT_POINTERS) return -ENOENT;
        get_datablock_by_idx(context, inod->direct_pointer[block_index], &datablock);
        if(datablock == NULL) return -ENOENT;
        bytes_available = block_size - block_offset;
        if(bytes_to_read > bytes_available){
            memcpy(buf + bytes_read, datablock + block_offset, bytes_available);
            bytes_to_read -= bytes_available;
            bytes_read += bytes_available;
        }else{
            memcpy(buf + bytes_read, datablock + block_offset, bytes_to_read);
            bytes_read += bytes_to_read;
            bytes_to_read = 0;
        }
        block_index++;
        block_offset = 0;
    }
    return bytes_read;
}

int myfs_write(const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod = NULL;
    get_inode_by_idx(context, fi->fh, &inod);
    if(inod == NULL) return -ENOENT;
    if(!S_ISREG(inod->inode_mode)) return -EISDIR;
    if(offset< 0) return -EINVAL;
    if(size == 0) return 0;

    // A partir de aquí encapsular en la funcion write_file
    uint16_t block_size = context->sb->datablock_size;
    size_t max_file_size = block_size * DIRECT_POINTERS;
    if(offset > max_file_size) return -EFBIG;
    if(size >max_file_size - offset) return -EFBIG;
    uint32_t block_index = offset / block_size;
    uint32_t block_offset = offset % block_size;
    uint32_t required_blocks = (size + offset) / block_size;
    if((size+offset) % block_size > 0){
        required_blocks++;
    }
    uint8_t *datablock;
    while(inod->allocated_blocks < required_blocks){
        get_free_datablock(context, inod, &datablock);
        if(datablock == NULL) return -ENOSPC;
        memset(datablock, 0, block_size);
    }
    size_t bytes_written = 0;
    size_t bytes_to_write = size;
    size_t bytes_available;
    while(bytes_written < size){
        if(block_index >= inod->allocated_blocks || block_index >= DIRECT_POINTERS) return -ENOENT;
        get_datablock_by_idx(context, inod->direct_pointer[block_index], &datablock);
        if(datablock == NULL) return -ENOENT;
        bytes_available = block_size - block_offset;
        if(bytes_to_write > bytes_available){
            memcpy(datablock + block_offset, buf + bytes_written, bytes_available);
            bytes_to_write -= bytes_available;
            bytes_written += bytes_available;
        }else{
            memcpy(datablock + block_offset, buf + bytes_written, bytes_to_write);
            bytes_written += bytes_to_write;
            bytes_to_write = 0;
        }
        block_index++;
        block_offset = 0;
    }
    if(offset + bytes_written > inod->file_size){
        inod->file_size = offset + bytes_written;
    }
    return bytes_written;
}

int myfs_create(const char *path, mode_t mode, struct fuse_file_info *fi){
    struct fuse_context *fuse_cont = fuse_get_context();
    myfs_context *context = fuse_cont->private_data;
    
    inode *inod;

    uint32_t inode_idx = get_inode_by_path(context, path, &inod);
    if (inod == NULL){ // File doesnt exist, we have to create it
        inode_idx = create_new_file(context, path, mode, fuse_cont->uid, fuse_cont->gid, &inod);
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
    return -ENOENT;
}

int myfs_mkdir(const char *path, mode_t mode){
    struct fuse_context *fuse_cont = fuse_get_context();
    myfs_context *context = fuse_cont->private_data;

    inode *inod;

    get_inode_by_path(context, path, &inod);
    if (inod == NULL){ // Dir does not exist, we have to create it
        create_new_directory(context, path, mode, fuse_cont->uid, fuse_cont->gid, &inod);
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
    return -ENOENT;
}

int myfs_rename(const char *oldpath , const char *newpath){
    return -ENOENT;
}

int myfs_chmod(const char *path, mode_t mode){
    return -ENOENT;
}

int myfs_chown(const char *path, uid_t uid, gid_t gid){
    return -ENOENT;
}

int myfs_truncate(const char *path, off_t offset){
    return -ENOENT;
}

int myfs_utimens(const char *path, const struct timespec tv[2]){
    myfs_context *context = (myfs_context*)fuse_get_context()->private_data;
    inode *inod;
    if (!get_inode_by_path(context, path, &inod)) return -ENOENT;

    inod->inode_atime = tv[0];
    inod->inode_mtime = tv[1];
    return 0;
}

int myfs_symlink(const char *target, const char *linkpath){
    return -ENOENT;
}

int myfs_hardlink(const char *oldpath, const char *newpath){
    return -ENOENT;
}
