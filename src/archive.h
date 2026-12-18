#ifndef ARCHIVE_H
#define ARCHIVE_H

#include "ha.h"
#include "misc.h"

extern Fheader hd;
extern int arcfile;
extern char arcname[256];

/* header/archive raw helpers */
int arc_open_read_fd(const char *name, U16B *count);
int arc_read_header(int fd, Fheader *h);
void arc_write_header_bytes(Fheader *h, int fd, long at);
void arc_write_signature(int fd, U16B count);
int arc_copy_raw(int srcfd, int dstfd, long start, long len);

/* store a scanned file/directory into archive fd (may append new entry) */
int store_entry(AddEntry *e, int fd, const char *arcname_for_progress);

/* merge/rebuild helpers */
int rebuild_existing(const char *srcname, const char *tmpname, int cmd,
                     int freshen, int update, int delete_mode,
                     U16B *arccnt_io, int *any_deleted);
int arc_temp_handle(void);
void arc_temp_close(void);
void arc_set_pos(long p);
long arc_get_pos(void);

extern int opt_method_code;
extern int opt_method_forced;

#endif
