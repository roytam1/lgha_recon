#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "ha.h"
#include "error.h"
#include "misc.h"
#include "platform.h"

struct culist {
    union {
        Voidfunc func;
        struct {
            char *name;
            int handle;
        } fileinfo;
    } arg;
    struct culist *prev, *next;
    unsigned char flags;
};

int skipemptypath = 0, sloppymatch = 1;
static struct culist cuhead;
static char g_arcname_buf[256] = "";

PNode *include_list = NULL;
PNode *exclude_list = NULL;
static PNode *include_tail = NULL;
static PNode *exclude_tail = NULL;
AddEntry *add_list = NULL;
AddEntry *add_tail = NULL;

const char *arc_filename(void)
{
    return g_arcname_buf;
}

void set_arc_filename(const char *s)
{
    strncpy(g_arcname_buf, s, sizeof(g_arcname_buf)-1);
    g_arcname_buf[sizeof(g_arcname_buf)-1] = 0;
}

void testsizes(void)
{
    if (sizeof(U16B) != 2) error(1, ERR_SIZE, "U16B");
    if (sizeof(S16B) != 2) error(1, ERR_SIZE, "S16B");
    if (sizeof(U32B) != 4) error(1, ERR_SIZE, "U32B");
    if (sizeof(S32B) != 4) error(1, ERR_SIZE, "S32B");
}

void *cu_add(unsigned char flags, ...)
{
    struct culist *ptr, *mark;
    va_list vaptr;
    char *string;

    mark = cuhead.next;
    ptr = (struct culist *)malloc(sizeof(struct culist));
    if (ptr == NULL) error(1, ERR_MEM, "add_cleanup()");
    ptr->flags = flags;
    va_start(vaptr, flags);
    if (flags & CU_FUNC) ptr->arg.func = va_arg(vaptr, Voidfunc);
    else if ((flags & CU_RMFILE) || (flags & CU_RMDIR)) {
        string = va_arg(vaptr, char *);
        ptr->arg.fileinfo.name = (char *)malloc(strlen(string) + 1);
        if (ptr->arg.fileinfo.name == NULL) error(1, ERR_MEM, "cu_add()");
        strcpy(ptr->arg.fileinfo.name, string);
        if (!(flags & CU_RMDIR)) ptr->arg.fileinfo.handle = va_arg(vaptr, int);
    }
    va_end(vaptr);
    ptr->next = cuhead.next;
    if (cuhead.next != NULL) cuhead.next->prev = ptr;
    ptr->prev = &cuhead;
    cuhead.next = ptr;
    return mark;
}

void *cu_getmark(void)
{
    return cuhead.next;
}

void cu_relax(void *mark)
{
    struct culist *ptr;

    for (ptr = cuhead.next; ptr != NULL && ptr != (struct culist *)mark; ptr = ptr->next) {
        if (ptr->flags & CU_CANRELAX) ptr->flags |= CU_RELAXED;
    }
}

void cu_do(void *mark)
{
    struct culist *ptr;

    for (ptr = cuhead.next; ptr != NULL && ptr != (struct culist *)mark;) {
        if ((ptr->flags & CU_FUNC) && ptr->arg.func != NULL) {
            if (!(ptr->flags & CU_RELAXED)) ptr->arg.func();
        }
        else if ((ptr->flags & CU_RMFILE) && ptr->arg.fileinfo.name != NULL) {
            pf_close(ptr->arg.fileinfo.handle);
            if (!(ptr->flags & CU_RELAXED))
                pf_remove(ptr->arg.fileinfo.name);
            free(ptr->arg.fileinfo.name);
        }
        else if ((ptr->flags & CU_RMDIR) && ptr->arg.fileinfo.name != NULL) {
            if (!(ptr->flags & CU_RELAXED)) pf_rmdir(ptr->arg.fileinfo.name);
            free(ptr->arg.fileinfo.name);
        }
        cuhead.next = ptr->next;
        if (cuhead.next) cuhead.next->prev = &cuhead;
        free(ptr);
        ptr = cuhead.next;
    }
}

char *getname(const char *fullname)
{
    static char name[256];
    const char *p = NULL;
    int i;

    for (i = (int)strlen(fullname) - 1; i >= 0; --i) {
        if (fullname[i] == '\\' || fullname[i] == '/' || (unsigned char)fullname[i] == 0xff) {
            p = fullname + i + 1;
            break;
        }
    }
    if (p == NULL) p = fullname;
    strncpy(name, p, sizeof(name)-1);
    name[sizeof(name)-1] = 0;
    return name;
}

char *getpath(const char *fullname)
{
    static char path[256];
    int i;

    for (i = (int)strlen(fullname) - 1; i >= 0; --i) {
        if (fullname[i] == '\\' || fullname[i] == '/' || (unsigned char)fullname[i] == 0xff) {
            if (i + 2 > (int)sizeof(path)) i = (int)sizeof(path) - 2;
            strncpy(path, fullname, (size_t)i + 1);
            path[i+1] = 0;
            return path;
        }
    }
    strcpy(path, "");
    return path;
}

char *fullpath(const char *path, const char *name)
{
    static char buf[512];
    size_t pl = path ? strlen(path) : 0;
    if (pl == 0) {
        strncpy(buf, name, sizeof(buf)-1);
        buf[sizeof(buf)-1] = 0;
        return buf;
    }
    if (pl + strlen(name) + 2 >= sizeof(buf)) return (char *)name;
    strcpy(buf, path);
    if (buf[pl-1] != '\\' && buf[pl-1] != ':' && buf[pl-1] != '/') {
        buf[pl++] = '\\';
        buf[pl] = 0;
    }
    strcat(buf, name);
    return buf;
}

void makepath(const char *hapath)
{
    char tmp[512];
    char *p;
    int i;

    strncpy(tmp, hapath, sizeof(tmp)-1);
    tmp[sizeof(tmp)-1] = 0;
    for (i = 0; tmp[i]; i++) {
        if (tmp[i] == '\\' || tmp[i] == '/') {
            if (i == 0) continue;
            if (tmp[i-1] == ':') continue;
            p = tmp + i;
            *p = 0;
            if (tmp[0] && !pf_exists(tmp)) pf_mkdir(tmp);
            *p = '\\';
        }
    }
}

void str_upper(char *s)
{
    while (*s) {
        if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 'a' + 'A');
        s++;
    }
}

int ha_stricmp(const char *a, const char *b)
{
    for (;;) {
        unsigned char ca = (unsigned char)*a++;
        unsigned char cb = (unsigned char)*b++;
        if (ca >= 'a' && ca <= 'z') ca = (unsigned char)(ca - 'a' + 'A');
        if (cb >= 'a' && cb <= 'z') cb = (unsigned char)(cb - 'a' + 'A');
        if (ca != cb) return (int)ca - (int)cb;
        if (ca == 0) return 0;
    }
}

void uppercase_patterns(PNode *p)
{
    while (p) {
        str_upper(p->pat);
        p = p->next;
    }
}

void append_dot_pattern(char *s, size_t sz)
{
    int n = (int)strlen(s);
    int i;
    for (i = n; i >= 1; --i) {
        char c = s[i-1];
        if (c == '.') return;
        if (c == '\\' || c == ':') break;
    }
    if ((size_t)n + 1 < sz) {
        s[n] = '.';
        s[n+1] = 0;
    }
}

void split_path_name(const char *src, char *path, char *name, size_t sz)
{
    int len = (int)strlen(src);
    int i;
    int sep = 0;

    for (i = len; i >= 1; --i) {
        if (src[i-1] == '\\' || src[i-1] == '/') { sep = i; break; }
    }
    if (sep > 0) {
        int pl = sep;
        if ((size_t)pl >= sz) pl = (int)sz - 1;
        memcpy(path, src, (size_t)pl);
        path[pl] = 0;
        strncpy(name, src + sep, sz - 1);
        name[sz-1] = 0;
    } else {
        path[0] = 0;
        strncpy(name, src, sz - 1);
        name[sz-1] = 0;
    }
}

void extract_path_prefix(const char *src, char *dst, size_t sz)
{
    int len = (int)strlen(src);
    int i;
    int sep = 0;
    for (i = len; i >= 1; --i) {
        if (src[i-1] == '\\' || src[i-1] == '/' || src[i-1] == ':') { sep = i; break; }
    }
    if (sep > 0) {
        int n = sep;
        if ((size_t)n >= sz) n = (int)sz - 1;
        memcpy(dst, src, (size_t)n);
        dst[n] = 0;
    } else {
        dst[0] = 0;
    }
}

void ensure_backslash(const char *src, char *dst, size_t sz)
{
    size_t n = strlen(src);
    if ((size_t)n + 2 >= sz) n = sz - 2;
    memcpy(dst, src, n);
    dst[n] = 0;
    if (n == 0 || (src[n-1] != '\\' && src[n-1] != '/' && src[n-1] != ':')) {
        dst[n] = '\\';
        dst[n+1] = 0;
    }
}

void append_ha_extension(char *s, size_t sz)
{
    int len = (int)strlen(s);
    int i;
    for (i = len; i >= 1; --i) {
        char c = s[i-1];
        if (c == '.') return;
        if (c == '\\' || c == '/' || c == ':') break;
    }
    if ((size_t)len + 3 < sz) {
        strcpy(s + len, dos_names_mode ? ".HA" : ".ha");
    }
}

void replace_with_exe(char *s, size_t sz)
{
    int len = (int)strlen(s);
    int i;
    int dot = -1;
    for (i = len; i >= 1; --i) {
        char c = s[i-1];
        if (c == '.') { dot = i - 1; break; }
        if (c == '\\' || c == '/' || c == ':') break;
    }
    if (dot >= 0) {
        if ((size_t)dot + 5 < sz) {
            memcpy(s + dot, ".EXE", 5);
        }
    } else {
        if ((size_t)len + 4 < sz) {
            strcpy(s + len, ".EXE");
        }
    }
}

int has_wildcard(const char *s)
{
    while (*s) {
        if (*s == '*' || *s == '?') return 1;
        s++;
    }
    return 0;
}

/* Exact port of LGHA's wildcard matcher (sub_148C1), with ASCII
   case-insensitive comparison so preserved-case names match DOS masks. */
static int wc_same(unsigned char a, unsigned char b)
{
    if (a >= 'a' && a <= 'z') a = (unsigned char)(a - 'a' + 'A');
    if (b >= 'a' && b <= 'z') b = (unsigned char)(b - 'a' + 'A');
    return a == b;
}

int wildcard_match(const char *pat, const char *str)
{
    typedef struct { int si, di; char ch; } Frame;
    Frame frames[32];
    int bx = 0;
    int si = 0, di = 0;
    int dx = (int)strlen(pat);
    int cx = (int)strlen(str);
    char al;

    for (;;) {
        /* loc_148DC */
        if (di < cx) goto loc_14913;
        /* loc_148E0 */
        for (;;) {
            if (si >= dx) return 1;
            al = pat[si++];
            if (al == '?') continue;
            if (al == '*') continue;
            si--;
            goto loc_148EE;
        }
      loc_14913:
        if (si >= dx) goto loc_148EE;
        al = pat[si++];
        if (wc_same((unsigned char)al, (unsigned char)str[di])) { di++; continue; }
        if (al == '*') goto loc_1492A;
        if (al != '?') goto loc_148EE;
        goto loc_14947;
      loc_1492A:
        if (si >= dx) return 1;
        al = pat[si++];
        if (al == '*') goto loc_1492A;
        if (al == '?') goto loc_1492A;
      loc_14937:
        if (di < cx) {
            if (wc_same((unsigned char)str[di], (unsigned char)al)) {
                al = '*';
                si--;
                goto loc_14947;
            }
            di++;
            goto loc_14937;
        }
        if (si < dx) goto loc_148EE;
        return 1;
      loc_14947:
        bx++;
        if (bx >= (int)(sizeof(frames)/sizeof(frames[0]))) return 0;
        frames[bx].si = si;
        frames[bx].di = di;
        frames[bx].ch = al;
        continue;
      loc_148EE:
        if (bx == 0) return 0;
        si = frames[bx].si;
        di = frames[bx].di;
        di++;
        if (di == cx - 1 || frames[bx].ch == '?') {
            bx--;
            continue;
        }
        if (di > cx) return 0;
        frames[bx].di++;
        continue;
    }
}

PNode *pattern_new(const char *pat)
{
    PNode *n = (PNode *)malloc(sizeof(PNode));
    if (!n) error(1, ERR_MEM, "pattern_new()");
    n->next = NULL;
    strncpy(n->pat, pat, sizeof(n->pat)-1);
    n->pat[sizeof(n->pat)-1] = 0;
    return n;
}

void add_pattern_to(PNode **head, PNode **tail, const char *pattern)
{
    PNode *n = pattern_new(pattern);
    if (!*head) *head = *tail = n;
    else { (*tail)->next = n; *tail = n; }
}

void clear_patterns(void)
{
    PNode *p = include_list;
    while (p) { PNode *n = p->next; free(p); p = n; }
    p = exclude_list;
    while (p) { PNode *n = p->next; free(p); p = n; }
    include_list = include_tail = NULL;
    exclude_list = exclude_tail = NULL;
}

void clear_add_list(void)
{
    AddEntry *p = add_list;
    while (p) { AddEntry *n = p->next; free(p); p = n; }
    add_list = add_tail = NULL;
}

/* sub_107D1: normalize a mask and add it (plus recursive variants). */
void add_mask_pattern(PNode **head, PNode **tail, const char *input, int cmd)
{
    char pat[256];
    char path[256], name[256], extra[512];

    if (!input || !input[0]) return;
    strncpy(pat, input, sizeof(pat)-1);
    pat[sizeof(pat)-1] = 0;
    if (pat[0] && pat[strlen(pat)-1] == '\\') {
        if (strlen(pat) + 3 < sizeof(pat)) strcat(pat, "*.*");
    } else {
        append_dot_pattern(pat, sizeof(pat));
    }

    if (cmd == 4 || (cmd != 1 && has_wildcard(pat))) {
        split_path_name(pat, path, name, sizeof(name));
        strncpy(extra, path, sizeof(extra)-1);
        extra[sizeof(extra)-1] = 0;
        if (strlen(extra) + 2 < sizeof(extra)) strcat(extra, "*\\");
        if (strlen(extra) + strlen(name) + 1 < sizeof(extra)) strcat(extra, name);
        add_pattern_to(head, tail, extra);
    }
    add_pattern_to(head, tail, pat);
}

void add_mask(const char *pattern)
{
    add_mask_pattern(&include_list, &include_tail, pattern, 0);
}

void add_include_mask(const char *input, int cmd)
{
    add_mask_pattern(&include_list, &include_tail, input, cmd);
}

void add_exclude_mask(const char *input, int cmd)
{
    add_mask_pattern(&exclude_list, &exclude_tail, input, cmd);
}

static void add_masks_file(PNode **head, PNode **tail, const char *pattern, int cmd)
{
    if (pattern[0] == '@') {
        FILE *f = fopen(pattern + 1, "rb");
        char line[512];
        int len = 0;
        int got_any = 0;
        int c;
        if (!f) return;
        for (;;) {
            c = fgetc(f);
            if (c == EOF || c == 0x1a) {
                if (got_any && len > 0) {
                    line[len] = 0;
                    add_mask_pattern(head, tail, line, cmd);
                }
                break;
            }
            got_any = 1;
            if (c == '\r') {
                int c2 = fgetc(f);
                if (c2 != '\n' && c2 != EOF) ungetc(c2, f);
                line[len] = 0;
                if (len > 0) add_mask_pattern(head, tail, line, cmd);
                else add_pattern_to(head, tail, "");
                len = 0;
            } else {
                if (len < (int)sizeof(line) - 1) line[len++] = (char)c;
            }
        }
        fclose(f);
    } else {
        add_mask_pattern(head, tail, pattern, cmd);
    }
}

void add_include_from_cli(const char *input, int cmd)
{
    add_masks_file(&include_list, &include_tail, input, cmd);
}

void add_exclude_from_cli(const char *input, int cmd)
{
    add_masks_file(&exclude_list, &exclude_tail, input, cmd);
}

int match_archive_name(const char *path, const char *name)
{
    char full[512], norm[512];
    PNode *p;
    int found = 0;

    strncpy(full, path ? path : "", sizeof(full)-1);
    full[sizeof(full)-1] = 0;
    if (strlen(full) + strlen(name) + 1 < sizeof(full)) strcat(full, name);
    strncpy(norm, full, sizeof(norm)-1);
    norm[sizeof(norm)-1] = 0;
    append_dot_pattern(norm, sizeof(norm));

    for (p = include_list; p; p = p->next) {
        if (wildcard_match(p->pat, norm)) { found = 1; break; }
    }
    if (!found) return 0;
    for (p = exclude_list; p; p = p->next) {
        if (wildcard_match(p->pat, norm)) return 0;
    }
    return 1;
}

void add_file_entry(const char *pathprefix, const char *name,
                    int attr, U32B dostime, U32B systime, U32B size,
                    int allow_hidden)
{
    char full[256];
    char norm[256];
    AddEntry *e, *p;
    PNode *pat;
    size_t pl = strlen(pathprefix);

    (void)allow_hidden;
    if (!option_attr_any && (attr & 6) != 0) return;
    if (pl + strlen(name) + 1 >= sizeof(full)) return;
    strcpy(full, pathprefix);
    strcat(full, name);
    if (dos_names_mode) str_upper(full);

    for (p = add_list; p; p = p->next) {
        if (ha_stricmp(p->full, full) == 0) return;
    }
    strcpy(norm, full);
    append_dot_pattern(norm, sizeof(norm));
    for (pat = exclude_list; pat; pat = pat->next) {
        if (wildcard_match(pat->pat, norm)) return;
    }

    e = (AddEntry *)malloc(sizeof(AddEntry));
    if (!e) error(1, ERR_MEM, "add_file_entry()");
    e->next = NULL;
    e->pathlen = (int)pl;
    e->flag = 0;
    e->attr = (unsigned char)attr;
    e->dostime = dostime;
    e->systime = systime ? systime : dos_to_std_time(dostime);
    e->size = size;
    strcpy(e->full, full);
    if (!add_list) add_list = add_tail = e;
    else { add_tail->next = e; add_tail = e; }
}

static int skip_name_ra(const char *name)
{
    if (ha_stricmp(name, "~LGHA~.~1~") == 0) return 1;
    if (ha_stricmp(name, g_arcname_buf) == 0) return 1;
    return 0;
}

static void scan_flat(const char *pattern_in, int store_dirs)
{
    char pattern[256], path[256], name[256];
    FindRec rec;

    strncpy(pattern, pattern_in, sizeof(pattern)-1);
    pattern[sizeof(pattern)-1] = 0;
    split_path_name(pattern, path, name, sizeof(name));

    if (!pf_find_first(pattern, &rec)) return;
    do {
        if (strcmp(rec.name, ".") == 0 || strcmp(rec.name, "..") == 0) continue;
        if (rec.attr & 0x10) continue;
        if (!skip_name_ra(rec.name))
            add_file_entry(path, rec.name, rec.attr, rec.dostime,
                           rec.systime, rec.size, 0);
    } while (pf_find_next(&rec));
    pf_find_close(&rec);

    if (store_dirs) {
        /* Original uses the literal "*.*" mask in the current directory. */
        if (pf_find_first("*.*", &rec)) {
            do {
                if (strcmp(rec.name, ".") == 0 || strcmp(rec.name, "..") == 0) continue;
                if (rec.attr & 0x10)
                    add_file_entry("", rec.name, rec.attr, rec.dostime,
                                   rec.systime, rec.size, 0);
            } while (pf_find_next(&rec));
            pf_find_close(&rec);
        }
    }
}

static void scan_recursive(const char *pattern_in, int store_dirs)
{
    char pattern[256], path[256], namepat[256], scanpat[512];
    FindRec rec;

    strncpy(pattern, pattern_in, sizeof(pattern)-1);
    pattern[sizeof(pattern)-1] = 0;
    split_path_name(pattern, path, namepat, sizeof(namepat));

    strncpy(scanpat, path, sizeof(scanpat)-1);
    scanpat[sizeof(scanpat)-1] = 0;
    if (strlen(scanpat) + 4 < sizeof(scanpat)) strcat(scanpat, "*.*");
    if (!pf_find_first(scanpat, &rec)) return;
    do {
        if (strcmp(rec.name, ".") == 0 || strcmp(rec.name, "..") == 0) continue;
        if (skip_name_ra(rec.name)) continue;
        if (rec.attr & 0x10) {
            if (store_dirs)
                add_file_entry(path, rec.name, rec.attr, rec.dostime,
                               rec.systime, rec.size, 0);
            {
                char child[512];
                strncpy(child, path, sizeof(child)-1);
                child[sizeof(child)-1] = 0;
                if (strlen(child) + strlen(rec.name) + 2 < sizeof(child)) {
                    strcat(child, rec.name);
                    strcat(child, "\\");
                }
                if (strlen(child) + strlen(namepat) + 1 < sizeof(child)) strcat(child, namepat);
                scan_recursive(child, store_dirs);
            }
        } else {
            char normname[256];
            strncpy(normname, rec.name, sizeof(normname)-1);
            normname[sizeof(normname)-1] = 0;
            append_dot_pattern(normname, sizeof(normname));
            if (wildcard_match(namepat, normname))
                add_file_entry(path, rec.name, rec.attr, rec.dostime,
                               rec.systime, rec.size, 0);
        }
    } while (pf_find_next(&rec));
    pf_find_close(&rec);
}

void scan_pattern(const char *pattern, int recurse, int store_dirs)
{
    if (recurse) scan_recursive(pattern, store_dirs);
    else scan_flat(pattern, store_dirs);
}

/* Date conversion: port of sub_151AA (DOS packed -> LGHA timestamp). */
U32B dos_to_ha_time(U32B dt)
{
    U16B date = (U16B)(dt >> 16);
    U16B tim = (U16B)(dt & 0xffff);
    U16B y = (U16B)((date >> 9) & 0x7f);
    U16B m = (U16B)((date >> 5) & 0x0f);
    U16B d = (U16B)(date & 0x1f);
    static const U16B mtab[16] = { 0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 366, 366, 366 };
    U32B days;
    U32B secs;
    U16B bx, ax;
    int dec;

    days = (U32B)((y + 10) * 365 + ((y + 11) >> 2));
    days += (U32B)d + (U32B)mtab[m];

    ax = (U16B)(y + 0x7bc);
    /* Original code's leap/century adjustment. */
    dec = 0;
    {
        U16B v = ax;
        int cf;
        cf = v & 1; v >>= 1;
        if (cf) dec = 1;
        else {
            cf = v & 1; v >>= 1;
            if (cf) dec = 1;
            else {
                if ((U16B)(v % 100) == 0) dec = 1;
                else if ((U16B)(m * 2) < 6) dec = 1;
            }
        }
    }
    if (dec && days > 0) days--;
    (void)bx;
    secs = (U32B)((tim >> 11) & 0x1f) * 3600UL
         + (U32B)((tim >> 5) & 0x3f) * 60UL
         + (U32B)(tim & 0x1f) * 2UL;
    return days * 86400UL + secs + 0x3840UL;
}

/* Inverse: port of sub_14FD6 (LGHA timestamp -> DOS packed). */
U32B ha_time_to_dos(U32B t)
{
    U32B eax = t - 0x3840UL;
    U32B days, secs;
    U32B cycles, rem;
    U32B year_off, year_since_1980;
    U16B bx, cx, di;
    U32B ax;
    static const U16B mtab[16] = { 366, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 366, 366, 366 };
    int i;

    days = eax / 86400UL;
    secs = eax % 86400UL;
    cycles = days / 1461UL;
    rem = days % 1461UL;
    year_off = cycles * 4UL;
    bx = 0;
    if (rem >= 365UL) { rem -= 365UL; bx++; }
    if (rem >= 365UL) { rem -= 365UL; bx++; }
    if (rem >= 366UL) { rem -= 366UL; bx++; }
    year_off += bx;
    year_since_1980 = year_off - 10UL;
    cx = (U16B)(year_since_1980 << 9);
    di = 13;
    ax = rem;
    for (i = 0; i < 13; i++) {
        U32B threshold;
        di--;
        threshold = mtab[di];
        if (bx == 2 && di >= 3) threshold++;
        if (ax >= threshold) {
            ax -= threshold;
            break;
        }
    }
    cx = (U16B)(cx + (di << 5));
    ax++;
    cx = (U16B)(cx + ax);
    {
        U32B hour, minute, second;
        hour = secs / 3600UL;
        minute = (secs % 3600UL) / 60UL;
        second = (secs % 60UL) / 2UL;
        ax = ((hour & 0x1f) << 11) | ((minute & 0x3f) << 5) | (second & 0x1f);
    }
    return ((U32B)cx << 16) | (ax & 0xffffUL);
}

/* Standard Unix/HA timestamp conversions (Ha32.dll / Unix HA port). */
U32B dos_to_std_time(U32B dt)
{
    U16B date = (U16B)(dt >> 16);
    U16B tim = (U16B)(dt & 0xffff);
    struct tm t;
    time_t r;

    memset(&t, 0, sizeof(t));
    t.tm_year = (int)((date >> 9) & 0x7f) + 80;
    t.tm_mon  = (int)((date >> 5) & 0x0f) - 1;
    t.tm_mday = (int)(date & 0x1f);
    t.tm_hour = (int)((tim >> 11) & 0x1f);
    t.tm_min  = (int)((tim >> 5) & 0x3f);
    t.tm_sec  = (int)(tim & 0x1f) * 2;
    t.tm_isdst = -1;
    r = mktime(&t);
    if (r < 0) return 0;
    return (U32B)r;
}

U32B std_time_to_dos(U32B t)
{
    time_t tt = (time_t)t;
    struct tm *lt = localtime(&tt);
    U32B date, tim;

    if (!lt) return 0;
    date = ((U32B)(lt->tm_year - 80) & 0x7fUL) << 9;
    date |= ((U32B)(lt->tm_mon + 1) & 0x0fUL) << 5;
    date |= (U32B)lt->tm_mday & 0x1fUL;
    tim = ((U32B)lt->tm_hour & 0x1fUL) << 11;
    tim |= ((U32B)lt->tm_min & 0x3fUL) << 5;
    tim |= ((U32B)(lt->tm_sec / 2)) & 0x1fUL;
    return (date << 16) | tim;
}

int header_uses_std_time(const Fheader *h)
{
    if (h->mdtype == UNIXMDH) return 1;
    if (dos_names_mode) return 0; /* /8: LGHA/DOS timestamp bias */
    return 1;                      /* default: Ha32 / standard HA time_t */
}

U32B header_time_to_dos(const Fheader *h)
{
    if (header_uses_std_time(h)) return std_time_to_dos(h->time);
    return ha_time_to_dos(h->time);
}

int header_is_dir(const Fheader *h)
{
    if (h->type == M_DIR) return 1;
    if (h->attr & 0x10) return 1;
    if (h->mdtype == UNIXMDH && h->mdilen >= 7) {
        if ((h->attr16 & 0xf000U) == 0x4000U) return 1;
    }
    return 0;
}

int header_is_special(const Fheader *h)
{
    if (h->type == M_SPECIAL) return 1;
    if (h->mdtype == UNIXMDH && h->mdilen >= 7) {
        unsigned int t = (unsigned int)(h->attr16 & 0xf000U);
        if (t == 0x1000U || t == 0x2000U || t == 0x6000U ||
            t == 0xa000U || t == 0xc000U)
            return 1;
    }
    return 0;
}

static int cmp_dt(U32B a, U32B b)
{
    S16B ah = (S16B)(a >> 16), bh = (S16B)(b >> 16);
    U16B al = (U16B)a, bl = (U16B)b;
    if (ah < bh) return -1;
    if (ah > bh) return 1;
    if (al < bl) return -1;
    if (al > bl) return 1;
    return 0;
}

/* Port of sub_10EC1. */
int find_add_match(const char *path, const char *name, U32B olen,
                   U32B archive_dostime, unsigned char attr, int no_paths,
                   AddEntry **match)
{
    char arc[512], arcn[512];
    U32B adt = archive_dostime;
    AddEntry *newer = NULL, *older = NULL;
    AddEntry *p;

    strncpy(arc, path ? path : "", sizeof(arc)-1);
    arc[sizeof(arc)-1] = 0;
    if (strlen(arc) + strlen(name) + 1 < sizeof(arc)) strcat(arc, name);
    strncpy(arcn, arc, sizeof(arcn)-1);
    arcn[sizeof(arcn)-1] = 0;
    append_dot_pattern(arcn, sizeof(arcn));

    for (p = add_list; p; p = p->next) {
        char ent[256], entn[256];
        if (p->flag != 0) continue;
        if (no_paths) {
            const char *base = p->full + p->pathlen;
            strncpy(ent, base, sizeof(ent)-1);
            ent[sizeof(ent)-1] = 0;
        } else {
            strncpy(ent, p->full, sizeof(ent)-1);
            ent[sizeof(ent)-1] = 0;
        }
        strncpy(entn, ent, sizeof(entn)-1);
        entn[sizeof(entn)-1] = 0;
        append_dot_pattern(entn, sizeof(entn));
        if (ha_stricmp(arcn, entn) != 0) continue;

        if (cmp_dt(adt, p->dostime) == 0 && attr == p->attr && olen == p->size) {
            *match = p;
            return 0;
        }
        {
            int c = cmp_dt(adt, p->dostime);
            if (c < 0 && newer == NULL) newer = p;      /* disk entry newer */
            if (c > 0 && older == NULL) older = p;      /* disk entry older */
        }
    }
    if (newer) { *match = newer; return 1; }
    if (older) { *match = older; return 3; }
    *match = NULL;
    return 5;
}
