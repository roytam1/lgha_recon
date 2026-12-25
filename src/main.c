#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "ha.h"
#include "error.h"
#include "haio.h"
#include "platform.h"
#include "misc.h"
#include "archive.h"
#include "cpy.h"
#include "asc.h"
#include "hsc.h"
#include "help_data.h"
#include "sfx_data.h"

char *myname = "lgha";
int quiet = 0;
int useattr = 0;
int special = 0;
int asc_maxcnt = 1024;
int asc_minlenlim = 8192;
int no_paths = 0;
int overwrite_all = 0;
int exit_code = 0;
int dos_names_mode = 0;

static int recurse_flag = 0;
static int store_dirs = 0;
static int full_list = 0;
static int pause_flag = 0;
static int touch_flag = 0;
static int move_flag = 0;
static int fresh_flag = 0;
static int update_flag = 0;
static int test_flag = 0;
static int end_options = 0;
static int cmd = 0;

static char archive_arg[256] = "";
static char extract_prefix[256] = "";
static char temp_prefix[256] = "";
static char temp_name[512] = "";
static int line_count = 0;

static const char banner1[] = "LGHA archiver v1.1g                  Copyright 1996-1999 by Lyapko George";
static const char banner2[] = "(based on HA v0.999c by Harri Hirvola)";

static void pause_check(void)
{
    line_count++;
    if (pause_flag && line_count >= 24) {
        printf("Press any key to continue...");
        fflush(stdout);
        (void)getchar();
        putchar('\r');
        fflush(stdout);
        line_count = 1;
    }
}

static void banner(void)
{
    if (!quiet) {
        printf("%s\n", banner1);
        printf("%s\n", banner2);
        printf("\n");
        line_count += 3;
        fflush(stdout);
    }
}

/* sub_109DF: decompress help, print up to '?', prompt for a key, then rest
 * (including the trailing NUL byte written by the original). */
static void show_help(void)
{
    static const char prompt[] = "Press any key to continue...";
    size_t i;
#ifdef _WIN32
    int oldmode = _setmode(_fileno(stdout), _O_BINARY);
#endif
    for (i = 0; i < HELP_DATA_LEN; i++) {
        if (help_data[i] == '?') {
            fwrite(prompt, 1, strlen(prompt), stdout);
            fflush(stdout);
            (void)getchar();
            fputc('\r', stdout);
        } else {
            fputc(help_data[i], stdout);
        }
    }
    fputc('\0', stdout);
    fflush(stdout);
#ifdef _WIN32
    if (oldmode >= 0) _setmode(_fileno(stdout), oldmode);
#endif
    exit(1);
}

static int parse_positive(const char *s, int defval)
{
    long v;
    char *endp;
    if (!*s) return defval;
    v = strtol(s, &endp, 10);
    if (endp == s) return defval;
    if (v <= 0) return defval;
    if (v > 65535L) v = 65535L;
    return (int)v;
}

static void parse_args(int argc, char **argv)
{
    int i;
    for (i = 1; i < argc; i++) {
        char arg[256];
        strncpy(arg, argv[i], sizeof(arg)-1);
        arg[sizeof(arg)-1] = 0;
        if ((arg[0] == '-' || arg[0] == '/') && !end_options) {
            char sw = arg[1];
            /* A bare "/" or "-" is ignored (verified against LGHA). */
            if (!sw) continue;
            if (sw >= 'a' && sw <= 'z') sw = (char)(sw - 'a' + 'A');
            switch (sw) {
              case '0':
              case '1':
              case '2':
                if (opt_method_code == 0) {
                    opt_method_code = (int)sw - '0' + 0x20;
                    opt_method_forced = 1;
                } else {
                    opt_method_forced = 0;
                }
                break;
              case '-': end_options = 1; break;
              case 'R': recurse_flag = 1; break;
              case 'P': pause_flag = 1; break;
              case 'D': store_dirs = 1; break;
              case 'F': full_list = 1; break;
              case 'M': move_flag = 1; break;
              case 'Q': quiet = 1; break;
              case '8': dos_names_mode = 1; break;
              case 'W': {
                  char tmp[256];
                  ensure_backslash(arg + 2, tmp, sizeof(tmp));
                  strcpy(temp_prefix, tmp);
                  break;
              }
              case 'E': no_paths = 1; break;
              case 'A': option_attr_any = 1; break;
              case 'O': overwrite_all = 1; break;
              case 'T': touch_flag = 1; break;
              case 'C': asc_maxcnt = parse_positive(arg + 2, asc_maxcnt); break;
              case 'L': asc_minlenlim = parse_positive(arg + 2, asc_minlenlim); break;
              case 'X': add_exclude_from_cli(arg + 2, cmd); break;
              default: show_help(); break;
            }
        } else if (cmd == 0) {
            char cc = arg[0];
            if (cc >= 'a' && cc <= 'z') cc = (char)(cc - 'a' + 'A');
            switch (cc) {
              case 'A': cmd = 1; break;
              case 'F': cmd = 1; fresh_flag = 1; break;
              case 'U': cmd = 1; update_flag = 1; break;
              case 'E': cmd = 2; break;
              case 'S': cmd = 5; break;
              case 'X': cmd = 2; recurse_flag = 1; break;
              case 'L': cmd = 4; break;
              case 'D': cmd = 3; break;
              case 'T': cmd = 2; test_flag = 1; break;
              default: show_help(); break;
            }
        } else if (archive_arg[0] == 0) {
            strncpy(archive_arg, arg, sizeof(archive_arg)-1);
            archive_arg[sizeof(archive_arg)-1] = 0;
        } else {
            size_t l = strlen(arg);
            if (cmd == 2 && l > 0 && (arg[l-1] == '\\' || arg[l-1] == ':')) {
                strncpy(extract_prefix, arg, sizeof(extract_prefix)-1);
                extract_prefix[sizeof(extract_prefix)-1] = 0;
            } else {
                add_include_from_cli(arg, cmd);
            }
        }
    }
    if (dos_names_mode) {
        str_upper(archive_arg);
        str_upper(temp_prefix);
        str_upper(extract_prefix);
        uppercase_patterns(include_list);
        uppercase_patterns(exclude_list);
    }
    if (!recurse_flag) no_paths = 1;
    append_ha_extension(archive_arg, sizeof(archive_arg));
    if (!include_list) {
        add_mask_pattern(&include_list, &include_list, "*.*", cmd);
    }
    strncpy(temp_name, temp_prefix, sizeof(temp_name)-1);
    temp_name[sizeof(temp_name)-1] = 0;
    if (strlen(temp_name) + 11 < sizeof(temp_name)) strcat(temp_name, "~LGHA~.~1~");
    set_arc_filename(archive_arg);
}

static void print_archive_header(const char *name, U16B count)
{
    if (!quiet) {
        printf("Archive: %s (%u files)\n\n", name, (unsigned)count);
        fflush(stdout);
        line_count += 2;
    }
}

static void read_key_echo(char *out)
{
    int c;
    do { c = getchar(); } while (c == '\n' || c == '\r');
    if (c == EOF) c = 'N';
    if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
    *out = (char)c;
    putchar(c);
    fflush(stdout);
}

static int confirm_overwrite_file(const char *path)
{
    if (overwrite_all) return 1;
    if (!pf_exists(path)) return 1;
    for (;;) {
        char ch;
        printf("\rOverwrite file %s ? (y/n/a/q) ", path);
        fflush(stdout);
        read_key_echo(&ch);
        if (ch == 'N') { printf("\n"); line_count++; return 0; }
        if (ch == 'Q') { return 2; }
        if (ch == 'A') { overwrite_all = 1; printf("\n"); line_count++; return 1; }
        if (ch == 'Y') { printf("\n"); line_count++; return 1; }
    }
}

static void make_parent_dirs(const char *path)
{
    char dir[256], name[256];
    size_t l;
    split_path_name(path, dir, name, sizeof(name));
    l = strlen(dir);
    if (l > 0 && (dir[l-1] == '\\' || dir[l-1] == '/')) {
        dir[l-1] = 0;
        l--;
    }
    if (l == 0) return;
    if (dir[l-1] == ':') return;
    if (pf_exists(dir)) return;
    make_parent_dirs(dir);
    pf_mkdir(dir);
    printf("Creating %s\n", dir);
    fflush(stdout);
}

static void replace_archive(const char *target, const char *tmppath)
{
    int attr = pf_get_attr(target);
    if (attr >= 0) pf_set_attr(target, 0);
    if (pf_exists(target)) pf_remove(target);
    if (pf_rename(tmppath, target) != 0) {
        char dir[256], newtmp[512];
        int src, dst;
        unsigned char buf[0x4000];
        int r;
        extract_path_prefix(target, dir, sizeof(dir));
        strcpy(newtmp, dir);
        if (strlen(newtmp) + 11 < sizeof(newtmp)) strcat(newtmp, "~LGHA~.~1~");
        if (!quiet) { }
        printf("Copying TMP to HA");
        fflush(stdout);
        src = pf_open_rdonly(tmppath);
        dst = pf_open_rw(newtmp);
        if (src < 0 || dst < 0) fatal_lgha(LERR_COPY_TMP);
        while ((r = pf_read(src, buf, sizeof(buf))) > 0) {
            if (pf_write(dst, buf, (unsigned)r) != r) fatal_lgha(LERR_WRITE_ERR);
        }
        pf_close(src);
        pf_close(dst);
        pf_remove(tmppath);
        strcpy((char *)tmppath, newtmp);
        if (pf_exists(target)) pf_remove(target);
        if (pf_rename(tmppath, target) != 0) fatal_lgha(LERR_COPY_TMP);
        printf("Done\n");
        fflush(stdout);
    }
    if (attr >= 0) pf_set_attr(target, attr);
}

static void do_add(void)
{
    PNode *pat;
    AddEntry *e;
    int exists;
    U16B arccnt = 0, orig_count = 0;
    int anydel = 0;
    int oldattr = -1;
    int fd;

    for (pat = include_list; pat; pat = pat->next) {
        scan_pattern(pat->pat, recurse_flag, store_dirs);
    }
    if (!add_list) fatal_lgha(LERR_NOTHING_ADD);
    if (fresh_flag || update_flag) {
        int chk = arc_open_read_fd(archive_arg, &orig_count);
        print_archive_header(archive_arg, orig_count);
        pf_close(chk);
    }

    exists = pf_exists(archive_arg);
    if (exists) {
        int tmpfd;
        if (!(fresh_flag || update_flag)) {
            int chk = arc_open_read_fd(archive_arg, &orig_count);
            print_archive_header(archive_arg, orig_count);
            pf_close(chk);
        }
        rebuild_existing(archive_arg, temp_name, 1, fresh_flag, update_flag, 0,
                         &arccnt, &anydel);
        tmpfd = arc_temp_handle();
        if (!fresh_flag) {
            for (e = add_list; e; e = e->next) {
                if (e->flag == 0) {
                    store_entry(e, tmpfd, archive_arg);
                    arccnt++;
                }
            }
        }
        arc_write_signature(tmpfd, arccnt);
        pf_close(tmpfd);
        arc_temp_close();
        oldattr = pf_get_attr(archive_arg);
        (void)oldattr;
        replace_archive(archive_arg, temp_name);
    } else {
        if (!quiet) {
            printf("Creating archive %s\n", archive_arg);
            fflush(stdout);
        }
        fd = pf_open_rw(archive_arg);
        if (fd < 0) fatal_lgha(LERR_OPEN_TMP);
        arc_set_pos(4);
        arc_write_signature(fd, 0);
        pf_lseek(fd, 4, PF_SEEK_SET);
        for (e = add_list; e; e = e->next) {
            if (e->flag == 0) {
                store_entry(e, fd, archive_arg);
                arccnt++;
            }
        }
        arc_write_signature(fd, arccnt);
        pf_close(fd);
    }
    if (move_flag) {
        for (e = add_list; e; e = e->next) {
            if (e->flag == 1) {
                printf("Deleting %s\n", e->full);
                fflush(stdout);
                if (e->attr & 0x10) pf_rmdir(e->full);
                else pf_remove(e->full);
            }
        }
    }
}

static void do_delete(void)
{
    U16B orig = 0, arccnt = 0;
    int anydel = 0;
    int tmpfd;
    int chk;

    chk = arc_open_read_fd(archive_arg, &orig);
    print_archive_header(archive_arg, orig);
    pf_close(chk);
    rebuild_existing(archive_arg, temp_name, 3, 0, 0, 1, &arccnt, &anydel);
    tmpfd = arc_temp_handle();
    if (!anydel) {
        pf_close(tmpfd);
        arc_temp_close();
        pf_remove(temp_name);
        printf("Nothing to do!\n");
        fflush(stdout);
        return;
    }
    if (arccnt == 0) {
        pf_close(tmpfd);
        arc_temp_close();
        pf_remove(temp_name);
        if (!quiet) {
            printf("Deleting empty archive\n");
            fflush(stdout);
        }
        pf_remove(archive_arg);
        return;
    }
    arc_write_signature(tmpfd, arccnt);
    pf_close(tmpfd);
    arc_temp_close();
    replace_archive(archive_arg, temp_name);
}

static void format_rate(U32B compressed, U32B original, char *out)
{
    U32B whole, tenth;
    if (original == 0) { whole = 100; tenth = 0; }
    else {
        U32B num = compressed * 100UL;
        whole = num / original;
        tenth = ((num % original) * 10UL) / original;
    }
    if (whole >= 100) {
        strcpy(out, "100.0%");
    } else {
        sprintf(out, " %02lu.%lu%%", (unsigned long)whole, (unsigned long)tenth);
    }
}

static void format_date(U32B t, char *out)
{
    U32B days, rem, cycles, dx, bx, year;
    U32B secs;
    static const U32B mtab[13] = { 366, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    int mon;
    int leap;

    days = t / 86400UL;
    secs = t % 86400UL;
    (void)secs;
    cycles = days / 1461UL;
    rem = days % 1461UL;
    year = cycles * 4UL;
    bx = 0;
    if (rem >= 365) { rem -= 365; bx++; }
    if (rem >= 365) { rem -= 365; bx++; }
    if (rem >= 366) { rem -= 366; bx++; }
    year += bx;
    year += 1970;
    dx = rem; /* day of year 0-based */
    leap = (bx == 2); /* 1970+2 mod4 == 2 is leap */
    mon = 12;
    while (mon > 1) {
        U32B thr = mtab[mon];
        if (leap && mon >= 3) thr++;
        if (dx >= thr) break;
        mon--;
    }
    {
        U32B thr = mtab[mon];
        if (leap && mon >= 3) thr++;
        dx -= thr;
    }
    sprintf(out, "%04lu-%02d-%02lu", (unsigned long)year, mon, (unsigned long)(dx + 1));
}

static void format_time(U32B t, char *out)
{
    U32B secs = t % 86400UL;
    unsigned h = (unsigned)(secs / 3600UL);
    unsigned m = (unsigned)((secs % 3600UL) / 60UL);
    unsigned s = (unsigned)(secs % 60UL);
    sprintf(out, "%02u:%02u:%02u", h, m, s);
}

static void format_entry_datetime(const Fheader *h, char *date, char *tim)
{
    if (header_uses_std_time(h)) {
        time_t tt = (time_t)h->time;
        struct tm *lt = localtime(&tt);
        if (lt) {
            sprintf(date, "%04d-%02d-%02d",
                    lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday);
            sprintf(tim, "%02d:%02d:%02d",
                    lt->tm_hour, lt->tm_min, lt->tm_sec);
            return;
        }
        format_date(h->time, date);
        format_time(h->time, tim);
        return;
    }
    {
        U32B t = h->time - 0x3840UL;
        format_date(t, date);
        format_time(t, tim);
    }
}

static void format_attr(unsigned char attr, unsigned char methodraw, char *out)
{
    unsigned char dl = attr;
    char method = 'U';
    out[0] = ' ';
    out[1] = (dl & 0x01) ? 'r' : '-';
    out[2] = (dl & 0x02) ? 'h' : '-';
    out[3] = (dl & 0x04) ? 's' : '-';
    out[4] = (dl & 0x10) ? 'd' : '-';
    out[5] = (dl & 0x20) ? 'a' : '-';
    switch (methodraw) {
      case 0x20: method = 'C'; break;
      case 0x21: method = 'A'; break;
      case 0x22: method = 'H'; break;
      case 0x2e: method = 'D'; break;
      case 0x2f: method = 'S'; break;
      default: method = 'U'; break;
    }
    out[6] = method;
    out[7] = 0;
}

static void do_list(void)
{
    int fd;
    U16B count;
    long pos;
    Fheader h;
    unsigned files = 0;
    U32B total_olen = 0, total_clen = 0;
    char total_rate[16];

    fd = arc_open_read_fd(archive_arg, &count);
    print_archive_header(archive_arg, count);
    if (full_list) {
        printf("Path\\\n");
        line_count++;
    }
    printf("  filename    original  compressed  rate     date      time   rhsdam  CRC-32\n");
    printf("============ ========== ========== ====== ========== ======== ====== ========\n");
    line_count += 2;
    pos = 4;
    {
        U16B i;
        char rate[16], date[32], tim[32], attr[16], crc[32];
        if (count == 0 && pf_filesize(fd) <= 4) {
            fatal_lgha(LERR_ARC_ERROR);
        }
        for (i = 0; i < count; i++) {
            long hpos;
            for (;;) {
                hpos = pos;
                pf_lseek(fd, hpos, PF_SEEK_SET);
                if (!arc_read_header(fd, &h)) fatal_lgha(LERR_ARC_ERROR);
                pos = hpos + (long)h.mylen + (long)h.clen;
                if (!h.deleted) break;
            }
            if (!match_archive_name(h.path, h.name)) {
                continue;
            }
            if (full_list) {
                if (h.path[0] == 0) printf("<none>\n");
                else printf("%s\n", h.path);
                pause_check();
            }
            format_rate(h.clen, h.olen, rate);
            format_entry_datetime(&h, date, tim);
            format_attr(h.attr, h.rawtype, attr);
            sprintf(crc, "%08lX", (unsigned long)h.crc);
            {
                int nlen = (int)strlen(h.name);
                int w = 23 - nlen;
                if (w < 0) w = 0;
                printf("%s", h.name);
                if (w > 0) printf("%*lu", w, (unsigned long)h.olen);
                else printf("%lu", (unsigned long)h.olen);
                printf("%11lu%7s%11s%9s%s%5.4s%4.4s\n",
                       (unsigned long)h.clen, rate, date, tim, attr,
                       crc, crc + 4);
            }
            total_olen += h.olen;
            total_clen += h.clen;
            files++;
            line_count++;
            if (pause_flag && line_count >= 24) pause_check();
        }
    }
    pf_close(fd);
    printf("============ ========== ========== ====== ========== ======== ====== ========\n");
    format_rate(total_clen, total_olen, total_rate);
    printf("%12u%11lu%11lu%7s\n", files,
           (unsigned long)total_olen, (unsigned long)total_clen, total_rate);
    fflush(stdout);
}

static int decode_entry(int infd, int outfd, const Fheader *h, const char *outname)
{
    U32B crc;
    long pos;

    pos = pf_lseek(infd, 0, PF_SEEK_CUR);
    (void)pos;
    if (h->rawtype == 0x20) {
        if (h->olen == 0) crc = 0;
        else cpy_transfer(infd, outfd, (outfd < 0), h->olen, &crc, quiet ? 0 : 1);
    } else if (h->rawtype == 0x21) {
        setinput(infd, 0, arcname);
        if (outfd >= 0) setoutput(outfd, CRCCALC | (quiet ? 0 : PROGDISP), outname);
        else setoutput(-1, CRCCALC | (quiet ? 0 : PROGDISP), "none ??");
        out_blocklen = 32768;
        totalsize = h->olen;
        if (h->olen != 0) asc_unpack();
        crc = getcrc();
    } else if (h->rawtype == 0x22) {
        setinput(infd, 0, arcname);
        if (outfd >= 0) setoutput(outfd, CRCCALC | (quiet ? 0 : PROGDISP), outname);
        else setoutput(-1, CRCCALC | (quiet ? 0 : PROGDISP), "none ??");
        totalsize = h->olen;
        if (h->olen != 0) hsc_unpack();
        crc = getcrc();
    } else {
        if (outfd >= 0) setoutput(outfd, CRCCALC, outname);
        else setoutput(-1, CRCCALC, "none ??");
        crc = getcrc();
    }
    return (int)crc;
}

static void apply_entry_time(const char *path, const Fheader *h)
{
    if (touch_flag) return;
    if (header_uses_std_time(h)) pf_set_unix_time_path(path, h->time);
    else pf_set_dostime_path(path, ha_time_to_dos(h->time));
}

static void apply_entry_attrs(const char *path, const Fheader *h)
{
    if (h->mdtype == UNIXMDH) {
        (void)pf_set_unix_attrs(path, h->attr16, h->uid, h->gid);
    } else {
        pf_set_attr(path, h->attr);
    }
}

static int create_raw_file(const char *path, const unsigned char *buf, U32B len)
{
    int fd = pf_open_create(path);
    if (fd < 0) return -1;
    if (len != 0 && (U32B)pf_write(fd, buf, (unsigned)len) != len) {
        pf_close(fd);
        return -1;
    }
    pf_close(fd);
    return 0;
}

static void extract_special(int fd, const Fheader *h, const char *outname)
{
    U32B n = h->clen;
    unsigned char *buf = NULL;
    U32B got;
    int done = 0;

    if (n != 0) {
        buf = (unsigned char *)malloc((size_t)n + 1);
        if (!buf) fatal_lgha(LERR_MEM);
        got = 0;
        while (got < n) {
            int r = pf_read(fd, buf + got, (unsigned)(n - got));
            if (r <= 0) fatal_lgha(LERR_READ_ERR);
            got += (U32B)r;
        }
        buf[n] = 0;
    }
    if (h->mdtype == UNIXMDH && h->mdilen >= 7) {
        unsigned int type = h->attr16 & 0xf000U;
        unsigned int mode = h->attr16 & 07777U;
        if (type == 0xa000U) {
            const char *target = buf ? (const char *)buf : "";
            if (pf_make_symlink(target, outname) == 0) {
                done = 1;
            } else {
                U32B l = n;
                if (l > 0 && buf[l-1] == 0) l--;
                if (create_raw_file(outname, buf, l) == 0) done = 1;
            }
        } else if (type == 0x1000U) {
            if (pf_make_fifo(outname, mode) == 0) done = 1;
            else if (create_raw_file(outname, buf, 0) == 0) done = 1;
        } else if (type == 0x2000U || type == 0x6000U) {
            unsigned long dev = 0;
            U32B cp = n;
            if (cp > sizeof(dev)) cp = sizeof(dev);
            if (cp && buf) memcpy(&dev, buf, (size_t)cp);
            if (pf_make_device(outname, mode, dev,
                               type == 0x6000U) == 0)
                done = 1;
            else if (create_raw_file(outname, buf, n) == 0) done = 1;
        } else {
            if (create_raw_file(outname, buf, 0) == 0) done = 1;
        }
    } else {
        if (create_raw_file(outname, buf, n) == 0) done = 1;
    }
    if (buf) free(buf);
    if (done) {
        apply_entry_time(outname, h);
        apply_entry_attrs(outname, h);
    }
}

static void do_extract(void)
{
    int fd;
    U16B count;
    long pos = 4;
    Fheader h;
    char outname[512];
    char method_name[8];

    fd = arc_open_read_fd(archive_arg, &count);
    print_archive_header(archive_arg, count);
    while (1) {
        long hpos = pos;
        long nextpos;
        pf_lseek(fd, hpos, PF_SEEK_SET);
        if (!arc_read_header(fd, &h)) break;
        nextpos = hpos + (long)h.mylen + (long)h.clen;
        if (h.deleted) { pos = nextpos; continue; }
        if (!match_archive_name(h.path, h.name)) { pos = nextpos; continue; }

        if (no_paths && !test_flag) {
            strncpy(outname, h.name, sizeof(outname)-1);
            outname[sizeof(outname)-1] = 0;
        } else {
            strncpy(outname, h.path, sizeof(outname)-1);
            outname[sizeof(outname)-1] = 0;
            if (strlen(outname) + strlen(h.name) + 1 < sizeof(outname)) strcat(outname, h.name);
        }
        if (!test_flag && extract_prefix[0]) {
            char tmp[512];
            strcpy(tmp, extract_prefix);
            if (strlen(tmp) + strlen(outname) + 1 < sizeof(tmp)) strcat(tmp, outname);
            strcpy(outname, tmp);
        }

        if (test_flag) {
            int crc;
            if (header_is_dir(&h)) {
                if (!quiet) { putchar('\r'); fflush(stdout); }
                pos = nextpos;
                continue;
            }
            if (header_is_special(&h)) {
                if (!quiet) {
                    printf("Testing SPC %sDONE\n", outname);
                    fflush(stdout);
                    pause_check();
                }
                pos = nextpos;
                continue;
            }
            if (!quiet) {
                printf("Testing %s %s", h.rawtype == 0x21 ? "ASC" : h.rawtype == 0x22 ? "HSC" : "CPY", outname);
                fflush(stdout);
            }
            crc = decode_entry(fd, -1, &h, outname);
            if ((U32B)crc != h.crc) {
                printf("CRC Error\n");
            } else if (!quiet) {
                printf("CRC OK\n");
            }
            fflush(stdout);
            if (!quiet) pause_check();
            pos = nextpos;
            continue;
        }

        if (header_is_dir(&h)) {
            make_parent_dirs(outname);
            if (!pf_exists(outname)) {
                pf_mkdir(outname);
                printf("Creating %s\n", outname);
                fflush(stdout);
                pause_check();
            }
            if (header_uses_std_time(&h)) apply_entry_time(outname, &h);
            if (h.mdtype == UNIXMDH) apply_entry_attrs(outname, &h);
            if (!quiet) { putchar('\r'); fflush(stdout); }
            pos = nextpos;
            continue;
        }

        if (header_is_special(&h)) {
            int resp = confirm_overwrite_file(outname);
            if (resp == 0) { pos = nextpos; continue; }
            if (resp == 2) break;
            make_parent_dirs(outname);
            if (pf_exists(outname)) {
                pf_set_attr(outname, 0);
                pf_remove(outname);
            }
            if (!quiet) {
                printf("Making SPC %s", outname);
                fflush(stdout);
            }
            extract_special(fd, &h, outname);
            if (!quiet) {
                printf("DONE\n");
                fflush(stdout);
                pause_check();
            }
            pos = nextpos;
            continue;
        }

        {
            int ofd;
            int crc;
            int resp = confirm_overwrite_file(outname);
            if (resp == 0) { pos = nextpos; continue; }
            if (resp == 2) { break; }
            pf_set_attr(outname, 0);
            ofd = pf_open_create(outname);
            if (ofd < 0) {
                make_parent_dirs(outname);
                ofd = pf_open_create(outname);
            }
            if (ofd < 0) {
                printf("Could not create %s\n", outname);
                fflush(stdout);
                exit_code = 11;
                pos = nextpos;
                continue;
            }
            if (!quiet) {
                if (h.rawtype == 0x21) strcpy(method_name, "ASC");
                else if (h.rawtype == 0x22) strcpy(method_name, "HSC");
                else strcpy(method_name, "CPY");
                printf("Unpacking %s %s", method_name, outname);
                fflush(stdout);
            }
            crc = decode_entry(fd, ofd, &h, outname);
            pf_close(ofd);
            apply_entry_time(outname, &h);
            apply_entry_attrs(outname, &h);
            if ((U32B)crc != h.crc) {
                printf("CRC Error\n");
            } else if (!quiet) {
                printf("CRC OK\n");
            }
            fflush(stdout);
            if (!quiet) pause_check();
        }
        pos = nextpos;
    }
    pf_close(fd);
}

static void do_sfx(void)
{
    int infd, outfd;
    U16B count;
    char outname[256];
    unsigned char buf[0x7fff];
    int r;

    infd = arc_open_read_fd(archive_arg, &count);
    print_archive_header(archive_arg, count);
    strncpy(outname, archive_arg, sizeof(outname)-1);
    outname[sizeof(outname)-1] = 0;
    replace_with_exe(outname, sizeof(outname));
    if (pf_exists(outname)) {
        char ch;
        printf("\rOverwrite file %s", outname);
        fputc('\0', stdout);
        fputc('\0', stdout);
        fputc('\0', stdout);
        printf("(Y/N)?");
        fflush(stdout);
        read_key_echo(&ch);
        if (ch != 'Y') {
            pf_close(infd);
            return;
        }
        printf("\n");
        line_count++;
    }
    outfd = pf_open_rw(outname);
    if (outfd < 0) fatal_lgha(LERR_COPY_TMP);
    if (pf_write(outfd, sfx_data, SFX_DATA_LEN) != SFX_DATA_LEN)
        fatal_lgha(LERR_WRITE_ERR);
    pf_lseek(infd, 0, PF_SEEK_SET);
    while ((r = pf_read(infd, buf, sizeof(buf))) > 0) {
        if (pf_write(outfd, buf, (unsigned)r) != r) fatal_lgha(LERR_WRITE_ERR);
    }
    if (r < 0) fatal_lgha(LERR_READ_ERR);
    pf_close(infd);
    pf_close(outfd);
}

int main(int argc, char **argv)
{
    myname = argv[0];
    testsizes();
    if (argc < 2) {
        banner();
        show_help();
    }
    parse_args(argc, argv);
    if (cmd == 0 || ha_stricmp(archive_arg, ".HA") == 0) {
        show_help();
    }
    banner();
    switch (cmd) {
      case 1: do_add(); break;
      case 2: do_extract(); break;
      case 3: do_delete(); break;
      case 4: do_list(); break;
      case 5: do_sfx(); break;
      default: show_help(); break;
    }
    cu_do(NULL);
    if (exit_code != 0) return exit_code;
    return lasterror;
}
