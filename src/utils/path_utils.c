#include "utils/path_utils.h"

#include <string.h>

int current_path_dentry(char *dst, const char *src, int max_length){
    int i = 0;
    while (i<max_length && src[i] != 0 && src[i] != '/'){
        dst[i] = src[i];
        i++;
    }

    // We've reached the MAX_NAME_LENGTH without finding '/' or string terminator
    // Dentry name is longer that permitted
    if (i==max_length){
        return 1;
    }

    dst[i] = 0;
    return 0;
}

int get_filename(char *dst, const char *path, int max_length){
    // Search '/' to know where filename begins
    size_t path_len = strlen(path);
    path+=path_len-1;
    int i = 0;
    while ((i < max_length) && (*path != '/')){
        i++;
        path--;
    }

    // Filename is bigger than max_length
    if (i==max_length){
        return 1;
    }

    // Store filename in dst
    path++;
    int j;
    for (j = 0; j<i; j++){
        dst[j] = *path;
        path++;
    }
    dst[j] = 0;

    return 0;
}

void skip_slashes(const char **path){
    while (**path == '/'){
        (*path)++;
    }
}

void remove_filename(char *path){
    size_t path_len = strlen(path);
    path += path_len-1;

    while (*path != '/'){
        path--;
    }

    // Terminate string earlier, on first slash '/' from the back
    path++;
    *path = 0;
}

void remove_trailing_slash(char *path){
    size_t path_len = strlen(path);
    path += path_len -1;
    if (*path == '/'){
        *path = 0;
    }
}