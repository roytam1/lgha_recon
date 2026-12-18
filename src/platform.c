#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <direct.h>
#include <sys/stat.h>
#include <errno.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
#include <utime.h>
#endif

#include "platform.h"

#ifdef _WIN32
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif
#endif

static int map_dos_attr(int fattrs)
{
    int a = 0;
#ifdef _WIN32
    if (fattrs & FILE_ATTRIBUTE_READONLY) a |= 0x01;
    if (fattrs & FILE_ATTRIBUTE_HIDDEN)   a |= 0x02;
    if (fattrs & FILE_ATTRIBUTE_SYSTEM)   a |= 0x04;
    if (fattrs & FILE_ATTRIBUTE_DIRECTORY)a |= 0x10;
    if (fattrs & FILE_ATTRIBUTE_ARCHIVE)  a |= 0x20;
#else
    (void)fattrs;
#endif
    return a;
}

#ifndef _WIN32
static int dos_to_unix_attr(int attr)
{
    int m = 0;
    if (attr & 0x01) m |= 0444; else m |= 0644;
    if (attr & 0x10) m |= 0111;
    (void)m;
    return attr;
}

static long filetime_from_dos(U32B dt)
{
    int date = (int)((dt >> 16) & 0xffff);
    int tim = (int)(dt & 0xffff);
    struct tm tms;
    memset(&tms, 0, sizeof(tms));
    tms.tm_year = ((date >> 9) & 0x7f) + 80;
    tms.tm_mon  = ((date >> 5) & 0xf) - 1;
    tms.tm_mday = date & 0x1f;
    tms.tm_hour = (tim >> 11) & 0x1f;
    tms.tm_min  = (tim >> 5) & 0x3f;
    tms.tm_sec  = (tim & 0x1f) * 2;
    tms.tm_isdst = -1;
    return (long)mktime(&tms);
}

static U32B dos_from_time(time_t t)
{
    struct tm *tms = localtime(&t);
    U32B date, tim;
    if (!tms) return 0;
    date = (U32B)((tms->tm_year - 80) << 9) | ((U32B)(tms->tm_mon + 1) << 5) | (U32B)tms->tm_mday;
    tim  = ((U32B)tms->tm_hour << 11) | ((U32B)tms->tm_min << 5) | (U32B)(tms->tm_sec / 2);
    return (date << 16) | tim;
}
#endif

int pf_open_rdonly(const char *path)
{
#ifdef _WIN32
    return _open(path, _O_RDONLY | _O_BINARY);
#else
    return open(path, O_RDONLY);
#endif
}

int pf_open_create(const char *path)
{
#ifdef _WIN32
    return _open(path, _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
    return open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
#endif
}

int pf_open_rw(const char *path)
{
#ifdef _WIN32
    return _open(path, _O_RDWR | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
    return open(path, O_RDWR | O_CREAT | O_TRUNC, 0666);
#endif
}

int pf_read(int fd, void *buf, unsigned len)
{
#ifdef _WIN32
    int r = _read(fd, buf, len);
#else
    int r = (int)read(fd, buf, len);
#endif
    return r;
}

int pf_write(int fd, const void *buf, unsigned len)
{
#ifdef _WIN32
    int w = _write(fd, buf, len);
#else
    int w = (int)write(fd, buf, len);
#endif
    return w;
}

long pf_lseek(int fd, long off, int whence)
{
#ifdef _WIN32
    return _lseek(fd, off, whence);
#else
    return (long)lseek(fd, (off_t)off, whence);
#endif
}

long pf_filesize(int fd)
{
    long cur = pf_lseek(fd, 0, PF_SEEK_CUR);
    long end = pf_lseek(fd, 0, PF_SEEK_END);
    if (cur >= 0) pf_lseek(fd, cur, PF_SEEK_SET);
    return end;
}

int pf_close(int fd)
{
#ifdef _WIN32
    return _close(fd);
#else
    return close(fd);
#endif
}

int pf_exists(const char *path)
{
#ifdef _WIN32
    DWORD a = GetFileAttributesA(path);
    return (a != INVALID_FILE_ATTRIBUTES);
#else
    struct stat st;
    return (stat(path, &st) == 0);
#endif
}

int pf_remove(const char *path)
{
#ifdef _WIN32
    if (!DeleteFileA(path)) return -1;
    return 0;
#else
    return remove(path);
#endif
}

int pf_rename(const char *oldpath, const char *newpath)
{
#ifdef _WIN32
    if (!MoveFileA(oldpath, newpath)) return -1;
    return 0;
#else
    return rename(oldpath, newpath);
#endif
}

int pf_mkdir(const char *path)
{
#ifdef _WIN32
    if (_mkdir(path) == 0) return 0;
    if (GetLastError() == ERROR_ALREADY_EXISTS) return -1;
    return -1;
#else
    return mkdir(path, 0777);
#endif
}

int pf_rmdir(const char *path)
{
#ifdef _WIN32
    return _rmdir(path);
#else
    return rmdir(path);
#endif
}

int pf_truncate(int fd, long len)
{
#ifdef _WIN32
    return _chsize(fd, len);
#else
    return ftruncate(fd, (off_t)len);
#endif
}

int pf_get_attr(const char *path)
{
#ifdef _WIN32
    DWORD a = GetFileAttributesA(path);
    if (a == INVALID_FILE_ATTRIBUTES) return -1;
    return map_dos_attr((int)a);
#else
    struct stat st;
    int a = 0;
    if (stat(path, &st) != 0) return -1;
    if (!(st.st_mode & 0222)) a |= 0x01;
    if (S_ISDIR(st.st_mode)) a |= 0x10;
    if (st.st_mode & 0111) a |= 0x10;
    a |= 0x20;
    return a;
#endif
}

int pf_set_attr(const char *path, int attr)
{
#ifdef _WIN32
    DWORD a = 0;
    if (attr & 0x01) a |= FILE_ATTRIBUTE_READONLY;
    if (attr & 0x02) a |= FILE_ATTRIBUTE_HIDDEN;
    if (attr & 0x04) a |= FILE_ATTRIBUTE_SYSTEM;
    if (attr & 0x20) a |= FILE_ATTRIBUTE_ARCHIVE;
    if (attr & 0x10) a |= FILE_ATTRIBUTE_DIRECTORY;
    if (a == 0) a = FILE_ATTRIBUTE_NORMAL;
    /* For directories always keep the directory attribute. */
    {
        DWORD cur = GetFileAttributesA(path);
        if (cur != INVALID_FILE_ATTRIBUTES && (cur & FILE_ATTRIBUTE_DIRECTORY))
            a |= FILE_ATTRIBUTE_DIRECTORY;
    }
    if (!SetFileAttributesA(path, a)) return -1;
    return 0;
#else
    int m;
    (void)dos_to_unix_attr(attr);
    if (attr & 0x10) return 0;
    m = (attr & 0x01) ? 0444 : 0666;
    return chmod(path, m);
#endif
}

U32B pf_get_dostime(const char *path)
{
#ifdef _WIN32
    HANDLE h;
    FILETIME ft, lft;
    WORD d = 0, t = 0;
    h = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!GetFileTime(h, NULL, NULL, &ft)) { CloseHandle(h); return 0; }
    CloseHandle(h);
    if (!FileTimeToLocalFileTime(&ft, &lft)) return 0;
    FileTimeToDosDateTime(&lft, &d, &t);
    return ((U32B)d << 16) | (U32B)t;
#else
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    return dos_from_time(st.st_mtime);
#endif
}

void pf_set_dostime_fd(int fd, U32B dt)
{
#ifdef _WIN32
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    FILETIME lft, ft;
    WORD d = (WORD)((dt >> 16) & 0xffff);
    WORD t = (WORD)(dt & 0xffff);
    if (h != INVALID_HANDLE_VALUE) {
        if (DosDateTimeToFileTime(d, t, &lft)) {
            if (LocalFileTimeToFileTime(&lft, &ft)) {
                SetFileTime(h, NULL, NULL, &ft);
            }
        }
    }
#else
    (void)fd; (void)dt;
#endif
}

void pf_set_dostime_path(const char *path, U32B dt)
{
#ifdef _WIN32
    HANDLE h;
    FILETIME lft, ft;
    WORD d = (WORD)((dt >> 16) & 0xffff);
    WORD t = (WORD)(dt & 0xffff);
    if (!DosDateTimeToFileTime(d, t, &lft)) return;
    if (!LocalFileTimeToFileTime(&lft, &ft)) return;
    h = CreateFileA(path, FILE_WRITE_ATTRIBUTES,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        SetFileTime(h, NULL, NULL, &ft);
        CloseHandle(h);
    }
#else
    struct utimbuf ut;
    ut.actime = filetime_from_dos(dt);
    ut.modtime = ut.actime;
    utime(path, &ut);
#endif
}

int pf_find_first(const char *pattern, FindRec *rec)
{
    memset(rec, 0, sizeof(*rec));
#ifdef _WIN32
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(pattern, &fd);
        if (h == INVALID_HANDLE_VALUE) { rec->valid = 0; return 0; }
        rec->handle = (void *)h;
        rec->valid = 1;
        {
            /* DOS programs see 8.3 short names; use the alternate name when
               Windows provides one for a long filename. */
            const char *src = fd.cAlternateFileName[0] ? fd.cAlternateFileName
                                                        : fd.cFileName;
            strncpy(rec->name, src, sizeof(rec->name) - 1);
            rec->name[sizeof(rec->name)-1] = 0;
            pf_uppercase(rec->name);
        }
        rec->attr = (unsigned char)map_dos_attr((int)fd.dwFileAttributes);
        rec->size = (U32B)fd.nFileSizeLow;
        {
            FILETIME lft;
            WORD d = 0, t = 0;
            if (FileTimeToLocalFileTime(&fd.ftLastWriteTime, &lft) &&
                FileTimeToDosDateTime(&lft, &d, &t)) {
                rec->dostime = ((U32B)d << 16) | (U32B)t;
            } else rec->dostime = 0;
        }
        return 1;
    }
#else
    {
        /* Simple POSIX implementation: scan directory and match pattern. */
        char dir[260], pat[260];
        const char *sep;
        DIR *dp;
        struct dirent *de;
        void *dh = 0;
        (void)pat;
        sep = strrchr(pattern, '/');
        if (!sep) sep = strrchr(pattern, '\\');
        if (sep) {
            size_t n = (size_t)(sep - pattern);
            if (n == 0) strcpy(dir, "/");
            else { memcpy(dir, pattern, n); dir[n] = 0; }
            strcpy(pat, sep + 1);
        } else { strcpy(dir, "."); strcpy(pat, pattern); }
        dp = opendir(dir);
        if (!dp) return 0;
        dh = (void *)dp;
        rec->handle = dh;
        rec->valid = 2;
        while ((de = readdir(dp)) != NULL) {
            if (strcmp(pat, "*.*") == 0 || strcmp(pat, "*") == 0 || strcmp(de->d_name, pat) == 0) {
                strncpy(rec->name, de->d_name, sizeof(rec->name)-1);
                rec->name[sizeof(rec->name)-1] = 0;
                pf_uppercase(rec->name);
                {
                    char full[520];
                    struct stat st;
                    strcpy(full, dir);
                    if (strlen(full) + 1 + strlen(de->d_name) < sizeof(full)) {
                        strcat(full, "/");
                        strcat(full, de->d_name);
                    } else full[0] = 0;
                    if (full[0] && stat(full, &st) == 0) {
                        rec->attr = 0x20;
                        if (S_ISDIR(st.st_mode)) rec->attr |= 0x10;
                        if (!(st.st_mode & 0222)) rec->attr |= 0x01;
                        rec->size = (U32B)st.st_size;
                        rec->dostime = dos_from_time(st.st_mtime);
                    }
                }
                return 1;
            }
        }
        closedir(dp);
        rec->valid = 0;
        return 0;
    }
#endif
}

int pf_find_next(FindRec *rec)
{
    if (!rec->valid) return 0;
#ifdef _WIN32
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = (HANDLE)rec->handle;
        if (!FindNextFileA(h, &fd)) return 0;
        {
            const char *src = fd.cAlternateFileName[0] ? fd.cAlternateFileName
                                                        : fd.cFileName;
            strncpy(rec->name, src, sizeof(rec->name) - 1);
            rec->name[sizeof(rec->name)-1] = 0;
            pf_uppercase(rec->name);
        }
        rec->attr = (unsigned char)map_dos_attr((int)fd.dwFileAttributes);
        rec->size = (U32B)fd.nFileSizeLow;
        {
            FILETIME lft;
            WORD d = 0, t = 0;
            if (FileTimeToLocalFileTime(&fd.ftLastWriteTime, &lft) &&
                FileTimeToDosDateTime(&lft, &d, &t)) {
                rec->dostime = ((U32B)d << 16) | (U32B)t;
            } else rec->dostime = 0;
        }
        return 1;
    }
#else
    {
        DIR *dp = (DIR *)rec->handle;
        struct dirent *de;
        while ((de = readdir(dp)) != NULL) {
            strncpy(rec->name, de->d_name, sizeof(rec->name)-1);
            rec->name[sizeof(rec->name)-1] = 0;
            pf_uppercase(rec->name);
            rec->attr = 0x20;
            rec->size = 0;
            rec->dostime = 0;
            return 1;
        }
        return 0;
    }
#endif
}

void pf_find_close(FindRec *rec)
{
    if (!rec->valid) return;
#ifdef _WIN32
    {
        HANDLE h = (HANDLE)rec->handle;
        if (h != INVALID_HANDLE_VALUE) FindClose(h);
    }
#else
    {
        DIR *dp = (DIR *)rec->handle;
        if (dp) closedir(dp);
    }
#endif
    rec->valid = 0;
}

void pf_uppercase(char *s)
{
    while (*s) {
        if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 'a' + 'A');
        s++;
    }
}

void pf_clean_path(char *dst, const char *src, size_t dstsz)
{
    size_t i = 0;
    while (*src && i + 1 < dstsz) {
        if (*src == '/') dst[i++] = '\\';
        else dst[i++] = *src;
        src++;
    }
    dst[i] = 0;
}
