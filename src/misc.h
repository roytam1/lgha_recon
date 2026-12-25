#ifndef MISC_H
#define MISC_H

#include "ha.h"

typedef void (*Voidfunc)(void);

void testsizes(void);
void *cu_add(unsigned char flags, ...);
void *cu_getmark(void);
void cu_relax(void *mark);
void cu_do(void *mark);
char *fullpath(const char *path, const char *name);
char *getpath(const char *fullname);
char *getname(const char *fullname);
void makepath(const char *hapath);

/* LGHA path/pattern helpers */
const char *arc_filename(void);
void set_arc_filename(const char *s);
void str_upper(char *s);
void append_dot_pattern(char *s, size_t sz);
void split_path_name(const char *src, char *path, char *name, size_t sz);
void extract_path_prefix(const char *src, char *dst, size_t sz);
void ensure_backslash(const char *src, char *dst, size_t sz);
void append_ha_extension(char *s, size_t sz);
void replace_with_exe(char *s, size_t sz);
int has_wildcard(const char *s);
int wildcard_match(const char *pat, const char *str);

typedef struct PNode {
    struct PNode *next;
    char pat[256];
} PNode;

typedef struct AddEntry {
    struct AddEntry *next;
    int pathlen;
    int flag;               /* 0 pending, 1 stored, 2 skip */
    unsigned char attr;
    U32B dostime;           /* (date << 16) | time */
    U32B systime;           /* standard time_t timestamp */
    U32B size;
    char full[256];
} AddEntry;

extern PNode *include_list;
extern PNode *exclude_list;
extern AddEntry *add_list;
extern AddEntry *add_tail;

void clear_patterns(void);
void clear_add_list(void);
void add_pattern_to(PNode **head, PNode **tail, const char *pattern);
void add_mask_pattern(PNode **head, PNode **tail, const char *input, int cmd);
void add_include_mask(const char *input, int cmd);
void add_exclude_mask(const char *input, int cmd);
void add_include_from_cli(const char *input, int cmd);
void add_exclude_from_cli(const char *input, int cmd);
int match_archive_name(const char *path, const char *name);
void add_file_entry(const char *pathprefix, const char *name,
                    int attr, U32B dostime, U32B systime, U32B size,
                    int allow_hidden);
void scan_pattern(const char *pattern, int recurse, int store_dirs);

/* time conversions */
U32B dos_to_ha_time(U32B dt);
U32B ha_time_to_dos(U32B t);
U32B dos_to_std_time(U32B dt);
U32B std_time_to_dos(U32B t);
int header_uses_std_time(const Fheader *h);
U32B header_time_to_dos(const Fheader *h);
int header_is_dir(const Fheader *h);
int header_is_special(const Fheader *h);
int ha_stricmp(const char *a, const char *b);
void uppercase_patterns(PNode *p);

/* find matching pending add entry for an archive entry */
int find_add_match(const char *path, const char *name, U32B olen,
                   U32B archive_dostime, unsigned char attr, int no_paths,
                   AddEntry **match);

#endif
