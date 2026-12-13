#ifndef _PATH_UTILS_H_
#define _PATH_UTILS_H_

// Stores in dst the first dentry object name found in src. If it exceeds max_length, returns 1, otherwise returns 0
int current_path_dentry(char *dst, const char *src, int max_length);

// Stores in dst the filename removing the preceeding path. If it exceeds max_length, returns 1, otherwise returns 0
int get_filename(char *dst, const char *path, int max_length);

// Move path pointer past slashes found in the path
void skip_slashes(const char **path);

// Terminates path string early to remove the filename, leaving just the preceeding path or parent directory
void remove_filename(char *path);

// Removes the trailing slash of string path, if it exists
void remove_trailing_slash(char *path);

#endif