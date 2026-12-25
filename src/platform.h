#ifndef PLATFORM_H
#define PLATFORM_H

#include "ha.h"

#define PF_SEEK_SET 0
#define PF_SEEK_CUR 1
#define PF_SEEK_END 2

typedef struct {
    char name[260];
    char dir[260];   /* directory scanned (POSIX enumeration) */
    unsigned char attr;
    U32B dostime;   /* DOS packed: (date << 16) | time */
    U32B systime;   /* standard Unix timestamp */
    U32B size;
    void *handle;   /* platform find handle */
    int valid;
} FindRec;

int pf_open_rdonly(const char *path);
int pf_open_create(const char *path);
int pf_open_rw(const char *path);
int pf_read(int fd, void *buf, unsigned len);
int pf_write(int fd, const void *buf, unsigned len);
long pf_lseek(int fd, long off, int whence);
long pf_filesize(int fd);
int pf_close(int fd);
int pf_exists(const char *path);
int pf_remove(const char *path);
int pf_rename(const char *oldpath, const char *newpath);
int pf_mkdir(const char *path);
int pf_rmdir(const char *path);
int pf_truncate(int fd, long len);

int pf_get_attr(const char *path);           /* returns DOS attr byte or -1 */
int pf_set_attr(const char *path, int attr);
int pf_set_unix_attrs(const char *path, unsigned int mode,
                      unsigned int uid, unsigned int gid);
U32B pf_get_dostime(const char *path);        /* (date<<16)|time */
void pf_set_dostime_fd(int fd, U32B dostime);
void pf_set_dostime_path(const char *path, U32B dostime);
void pf_set_unix_time_path(const char *path, U32B t);

int pf_make_symlink(const char *target, const char *path);
int pf_make_fifo(const char *path, unsigned int mode);
int pf_make_device(const char *path, unsigned int mode,
                   unsigned long dev, int is_block);

int pf_find_first(const char *pattern, FindRec *rec);
int pf_find_next(FindRec *rec);
void pf_find_close(FindRec *rec);

void pf_uppercase(char *s);
void pf_clean_path(char *dst, const char *src, size_t dstsz);

#endif
