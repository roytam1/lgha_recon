#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "ha.h"
#include "haio.h"
#include "archive.h"
#include "misc.h"
#include "platform.h"
#include "error.h"
#include "cpy.h"
#include "asc.h"
#include "hsc.h"

Fheader hd;
int arcfile = -1;
char arcname[256] = "";

long arc_pos = 0;

int opt_method_code = 0;
int opt_method_forced = 0;
int option_attr_any = 0;

void arc_set_pos(long p) { arc_pos = p; }
long arc_get_pos(void) { return arc_pos; }

static void print_final_ratio(U32B clen, U32B olen)
{
    U32B whole, tenth;
    if (quiet) return;
    if (olen == 0) {
        printf("100.0%%\n");
        fflush(stdout);
        return;
    }
    whole = (clen * 100UL) / olen;
    if (whole >= 100) {
        printf("100.0%%\n");
        fflush(stdout);
        return;
    }
    tenth = ((clen * 100UL) % olen) * 10UL / olen;
    printf("%02lu.%lu%%\n", (unsigned long)whole, (unsigned long)tenth);
    fflush(stdout);
}

static void display_packing(const AddEntry *e, const char *mname)
{
    if (quiet) return;
    printf("\rPacking %s %s", mname, e->full);
    fflush(stdout);
}

static U16B get_le16(const unsigned char *b)
{
    return (U16B)((U16B)b[0] | ((U16B)b[1] << 8));
}

static U32B get_le32(const unsigned char *b)
{
    return (U32B)b[0] | ((U32B)b[1] << 8) | ((U32B)b[2] << 16) | ((U32B)b[3] << 24);
}

static void put_le16(unsigned char *b, U16B v)
{
    b[0] = (unsigned char)(v & 0xff);
    b[1] = (unsigned char)((v >> 8) & 0xff);
}

static void put_le32(unsigned char *b, U32B v)
{
    b[0] = (unsigned char)(v & 0xff);
    b[1] = (unsigned char)((v >> 8) & 0xff);
    b[2] = (unsigned char)((v >> 16) & 0xff);
    b[3] = (unsigned char)((v >> 24) & 0xff);
}

static int read_exact(int fd, unsigned char *buf, int n)
{
    int got = 0;
    while (got < n) {
        int r = pf_read(fd, buf + got, (unsigned)(n - got));
        if (r <= 0) return 0;
        got += r;
    }
    return 1;
}

int arc_open_read_fd(const char *name, U16B *count)
{
    unsigned char sig[4];
    int fd, got = 0;

    set_arc_filename(name);
    if (!pf_exists(name)) fatal_lgha(LERR_ARCHIVE_NF);
    fd = pf_open_rdonly(name);
    if (fd < 0) fatal_lgha(LERR_ARCHIVE_NF);
    memset(sig, 0, sizeof(sig));
    while (got < 4) {
        int r = pf_read(fd, sig + got, (unsigned)(4 - got));
        if (r < 0) { pf_close(fd); fatal_lgha(LERR_READ_ERR); }
        if (r == 0) break;
        got += r;
    }
    if (got < 2 || sig[0] != 'H' || sig[1] != 'A') {
        pf_close(fd);
        fatal_lgha(LERR_INVALID_ARC);
    }
    *count = get_le16(sig + 2);
    return fd;
}

int arc_read_header(int fd, Fheader *h)
{
    unsigned char b[17];
    unsigned char c;
    unsigned char mi[255];
    long hpos;
    int i;

    memset(h, 0, sizeof(*h));
    hpos = pf_lseek(fd, 0, PF_SEEK_CUR);
    if (hpos < 0) return 0;
    if (!read_exact(fd, b, 17)) return 0;
    if (b[0] == 0xff) {
        /* Deleted entry marker used by original HA / Ha32 / Unix HA. */
        h->deleted = 1;
        h->rawtype = 0xff;
        h->type = (unsigned char)(b[0] & 0x0f);
        h->ver = (unsigned char)(b[0] >> 4);
    } else if ((b[0] >= 0x20 && b[0] <= 0x22) || b[0] == 0x2e || b[0] == 0x2f) {
        h->rawtype = b[0];
        h->type = (unsigned char)(b[0] & 0x0f);
        h->ver = (unsigned char)(b[0] >> 4);
    } else {
        return 0;
    }
    h->clen = get_le32(b + 1);
    h->olen = get_le32(b + 5);
    h->crc = get_le32(b + 9);
    h->time = get_le32(b + 13);
    if (!h->deleted && (S32B)h->clen > (S32B)h->olen) return 0;

    i = 0;
    for (;;) {
        if (!read_exact(fd, &c, 1)) return 0;
        if (c == 0) break;
        if (dos_names_mode && c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        if (c == 0xff) c = '\\';
        if (i < (int)sizeof(h->path) - 1) h->path[i++] = (char)c;
        else return 0;
    }
    h->path[i] = 0;

    i = 0;
    for (;;) {
        if (!read_exact(fd, &c, 1)) return 0;
        if (c == 0) break;
        if (dos_names_mode && c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        if (i < (int)sizeof(h->name) - 1) h->name[i++] = (char)c;
        else return 0;
    }
    h->name[i] = 0;

    if (!read_exact(fd, &c, 1)) return 0;
    h->mdilen = c;
    if (h->mdilen > 0) {
        if (!read_exact(fd, mi, (int)h->mdilen)) return 0;
        h->mdtype = mi[0];
        if (h->mdtype == MSDOSMDH && h->mdilen >= 2) {
            h->attr = mi[1];
            h->attr16 = h->attr;
        } else if (h->mdtype == UNIXMDH && h->mdilen >= 7) {
            unsigned int mode;
            h->attr16 = (U16B)(mi[1] | ((U16B)mi[2] << 8));
            h->uid = (U16B)(mi[3] | ((U16B)mi[4] << 8));
            h->gid = (U16B)(mi[5] | ((U16B)mi[6] << 8));
            mode = h->attr16;
            h->attr = 0;
            if ((mode & 0xf000U) == 0x4000U) h->attr |= 0x10;
            else h->attr |= 0x20;
            if (!(mode & 0x0080U)) h->attr |= 0x01;
        } else {
            /* Ha32/HA compatibility fallback for non-MS-DOS headers. */
            h->attr = (h->type == M_DIR) ? 0x10 : 0x20;
            h->attr16 = h->attr;
        }
    } else {
        h->mdtype = 0;
        h->attr = (h->type == M_DIR) ? 0x10 : 0x20;
        h->attr16 = h->attr;
    }
    h->mylen = h->mdilen + 20u + (unsigned)strlen(h->path) + (unsigned)strlen(h->name);
    if (pf_lseek(fd, hpos + (long)h->mylen, PF_SEEK_SET) < 0) return 0;
    return 1;
}

void arc_write_header_bytes(Fheader *h, int fd, long at)
{
    unsigned char buf[600];
    unsigned char *p = buf;
    size_t i, plen, nlen;
    U32B raw;

    raw = ((U32B)h->ver << 4) | (U32B)h->type;
    p[0] = (unsigned char)(raw & 0xff);
    put_le32(p + 1, h->clen);
    put_le32(p + 5, h->olen);
    put_le32(p + 9, h->crc);
    put_le32(p + 13, h->time);
    p += 17;
    plen = strlen(h->path);
    for (i = 0; i < plen; i++) {
        char c = h->path[i];
        if (c == '\\') c = (char)0xff;
        *p++ = (unsigned char)c;
    }
    *p++ = 0;
    nlen = strlen(h->name);
    for (i = 0; i < nlen; i++) *p++ = (unsigned char)h->name[i];
    *p++ = 0;
    *p++ = (unsigned char)h->mdilen;
    *p++ = h->mdtype;
    *p++ = h->attr;
    if (pf_lseek(fd, at, PF_SEEK_SET) < 0) fatal_lgha(LERR_WRITE_ERR);
    if (pf_write(fd, buf, (unsigned)(p - buf)) != (int)(p - buf))
        fatal_lgha(LERR_WRITE_ERR);
}

void arc_write_signature(int fd, U16B count)
{
    unsigned char sig[4];
    sig[0] = 'H';
    sig[1] = 'A';
    put_le16(sig + 2, count);
    if (pf_lseek(fd, 0, PF_SEEK_SET) < 0) fatal_lgha(LERR_WRITE_ERR);
    if (pf_write(fd, sig, 4) != 4) fatal_lgha(LERR_WRITE_ERR);
    pf_lseek(fd, arc_pos, PF_SEEK_SET);
}

int arc_copy_raw(int srcfd, int dstfd, long start, long len)
{
    unsigned char buf[0x4000];
    long left = len;
    if (pf_lseek(srcfd, start, PF_SEEK_SET) < 0) return 0;
    while (left > 0) {
        int want = (left > (long)sizeof(buf)) ? (int)sizeof(buf) : (int)left;
        int r = pf_read(srcfd, buf, (unsigned)want);
        if (r != want) return 0;
        if (pf_write(dstfd, buf, (unsigned)r) != r) return 0;
        left -= r;
    }
    return 1;
}

static void trial_compress(int srcfd, long seek_to, long limit, int method, U32B *size)
{
    pf_lseek(srcfd, seek_to, PF_SEEK_SET);
    setinput(srcfd, 0, "trial");
    setinput_limit(limit);
    setoutput(-1, 0, "trial");
    if (method == M_ASC) asc_pack();
    else hsc_pack();
    *size = ocnt;
    setinput_limit(-1);
}

static void encode_one(int srcfd, int fd, long datapos, const char *srcpath,
                       const char *arcname_for_progress, int method,
                       U32B olen, U32B *crc_out, U32B *clen_out)
{
    pf_lseek(srcfd, 0, PF_SEEK_SET);
    if (pf_lseek(fd, datapos, PF_SEEK_SET) < 0) fatal_lgha(LERR_WRITE_ERR);
    totalsize = olen;
    if (method == M_CPY) {
        cpy_transfer(srcfd, fd, 0, olen, crc_out, quiet ? 0 : 1);
        *clen_out = olen;
        return;
    }
    setinput(srcfd, CRCCALC | (quiet ? 0 : PROGDISP), srcpath);
    setoutput(fd, 0, arcname_for_progress);
    if (method == M_ASC) asc_pack();
    else hsc_pack();
    *crc_out = getcrc();
    *clen_out = ocnt;
}

int store_entry(AddEntry *e, int fd, const char *arcname_for_progress)
{
    char srcpath[256];
    char spath[256], sname[256];
    Fheader h;
    U32B olen, clen, crc;
    int method;
    int srcfd = -1;
    long hpos, hlen, datapos;
    int is_dir = (e->attr & 0x10) != 0;

    e->flag = 1;
    strcpy(srcpath, e->full);
    olen = e->size;

    memset(&h, 0, sizeof(h));
    h.ver = MYVER;
    h.olen = olen;
    h.time = dos_names_mode ? dos_to_ha_time(e->dostime)
                            : (e->systime ? e->systime
                                          : dos_to_std_time(e->dostime));
    h.mdilen = 2;
    h.mdtype = MSDOSMDH;
    h.attr = e->attr;
    crc = 0;

    if (no_paths) {
        spath[0] = 0;
        strncpy(sname, e->full + e->pathlen, sizeof(sname)-1);
        sname[sizeof(sname)-1] = 0;
    } else {
        int plen = e->pathlen;
        if (plen > (int)sizeof(spath)-1) plen = (int)sizeof(spath)-1;
        memcpy(spath, e->full, (size_t)plen);
        spath[plen] = 0;
        strncpy(sname, e->full + e->pathlen, sizeof(sname)-1);
        sname[sizeof(sname)-1] = 0;
    }
    strcpy(h.path, spath);
    strcpy(h.name, sname);
    h.mylen = 22u + (unsigned)strlen(h.path) + (unsigned)strlen(h.name);

    hpos = arc_pos;
    hlen = (long)h.mylen;
    datapos = hpos + hlen;

    method = M_CPY;
    clen = 0;
    if (e->attr & 7) pf_set_attr(srcpath, 0);

    if (!is_dir && olen != 0) {
        srcfd = pf_open_rdonly(srcpath);
        if (srcfd < 0) fatal_lgha(LERR_READ_ERR);

        if (opt_method_forced) {
            int m;
            if (opt_method_code == 0x20) m = M_CPY;
            else if (opt_method_code == 0x21) m = M_ASC;
            else m = M_HSC;
            method = m;
            display_packing(e, m == M_CPY ? "CPY" : m == M_ASC ? "ASC" : "HSC");
            encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                       method, olen, &crc, &clen);
            if (method != M_CPY && clen > olen) {
                display_packing(e, "CPY");
                encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                           M_CPY, olen, &crc, &clen);
                method = M_CPY;
            }
        } else if (opt_method_code != 0 || olen <= 0xc000UL) {
            U32B asc_crc, asc_clen, hsc_crc, hsc_clen;
            display_packing(e, "ASC");
            encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                       M_ASC, olen, &asc_crc, &asc_clen);
            display_packing(e, "HSC");
            encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                       M_HSC, olen, &hsc_crc, &hsc_clen);
            if (hsc_clen <= asc_clen) {
                method = M_HSC; crc = hsc_crc; clen = hsc_clen;
            } else {
                display_packing(e, "ASC");
                encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                           M_ASC, olen, &crc, &clen);
                method = M_ASC;
            }
            if (clen > olen) {
                display_packing(e, "CPY");
                encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                           M_CPY, olen, &crc, &clen);
                method = M_CPY;
            }
        } else {
            /* large file default: sample both methods at file midpoint */
            long fsize = pf_filesize(srcfd);
            long mid = fsize / 2;
            U32B asc_s, hsc_s;
            trial_compress(srcfd, mid, 0x6000L, M_ASC, &asc_s);
            trial_compress(srcfd, mid, 0x6000L, M_HSC, &hsc_s);
            if (hsc_s > asc_s) method = M_ASC;
            else {
                U32B diff = asc_s - hsc_s;
                if (diff >= (asc_s >> 7)) method = M_HSC;
                else method = M_ASC;
            }
            display_packing(e, method == M_HSC ? "HSC" : "ASC");
            encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                       method, olen, &crc, &clen);
            if (clen > olen) {
                display_packing(e, "CPY");
                encode_one(srcfd, fd, datapos, srcpath, arcname_for_progress,
                           M_CPY, olen, &crc, &clen);
                method = M_CPY;
            }
        }
        pf_close(srcfd);
    } else if (is_dir) {
        method = M_DIR;
        if (!quiet) {
            printf("\rStoring %s", e->full);
            fflush(stdout);
        }
    } else {
        method = M_CPY;
        display_packing(e, "CPY");
    }
    pf_set_attr(srcpath, e->attr);

    h.clen = clen;
    h.crc = crc;
    h.type = (unsigned char)((method == M_DIR) ? M_DIR : method);
    h.ver = MYVER;
    /* Original writes zero bytes at the logical end before writing the
       header; DOS truncates the file to that position. */
    if (pf_truncate(fd, hpos + hlen + (long)clen) < 0)
        fatal_lgha(LERR_WRITE_ERR);
    arc_write_header_bytes(&h, fd, hpos);
    arc_pos = hpos + hlen + (long)clen;
    pf_lseek(fd, arc_pos, PF_SEEK_SET);
    print_final_ratio(clen, olen);
    return 1;
}

int rebuild_existing(const char *srcname, const char *tmpname, int cmd,
                     int freshen, int update, int delete_mode,
                     U16B *arccnt_io, int *any_deleted)
{
    int srcfd, dstfd;
    U16B count;
    U16B arccnt;

    srcfd = arc_open_read_fd(srcname, &count);
    arccnt = count;
    dstfd = pf_open_rw(tmpname);
    if (dstfd < 0) fatal_lgha(LERR_OPEN_TMP);
    /* copy the 4-byte archive signature as initial placeholder */
    arc_pos = 0;
    pf_lseek(dstfd, 0, PF_SEEK_SET);
    if (!arc_copy_raw(srcfd, dstfd, 0, 4)) fatal_lgha(LERR_READ_ERR);
    arc_pos = 4;
    pf_lseek(srcfd, 4, PF_SEEK_SET);
    *any_deleted = 0;

    for (;;) {
        long hpos = pf_lseek(srcfd, 0, PF_SEEK_CUR);
        long nextpos;
        if (hpos < 0) break;
        if (!arc_read_header(srcfd, &hd)) break;
        nextpos = hpos + (long)hd.mylen + (long)hd.clen;
        if (hd.deleted) {
            pf_lseek(srcfd, nextpos, PF_SEEK_SET);
            continue;
        }

        if (cmd == 1) {
            AddEntry *matched = NULL;
            int action = find_add_match(hd.path, hd.name, hd.olen,
                                        header_time_to_dos(&hd),
                                        hd.attr, no_paths, &matched);
            int keep = 1;
            int replace = 0;
            if (action == 0) {
                if (freshen || update) {
                    if (matched) matched->flag = 2;
                    keep = 1;
                } else {
                    keep = 0; replace = 1;
                }
            } else if (action == 1) {
                keep = 0; replace = 1;
            } else if (action == 3) {
                if (freshen) {
                    keep = 1;
                } else if (update) {
                    if (matched) matched->flag = 2;
                    keep = 1;
                } else {
                    keep = 0; replace = 1;
                }
            } else { /* 5 */
                keep = 1;
            }
            if (keep) {
                pf_lseek(dstfd, arc_pos, PF_SEEK_SET);
                if (!arc_copy_raw(srcfd, dstfd, hpos, (long)hd.mylen + (long)hd.clen))
                    fatal_lgha(LERR_READ_ERR);
                arc_pos += (long)hd.mylen + (long)hd.clen;
            } else if (replace && matched) {
                arccnt--;
                store_entry(matched, dstfd, srcname);
                arccnt++;
            }
        } else if (delete_mode) {
            if (match_archive_name(hd.path, hd.name)) {
                /* sub_1179A temporarily sets quiet=1, so no per-file text. */
                arccnt--;
                *any_deleted = 1;
            } else {
                pf_lseek(dstfd, arc_pos, PF_SEEK_SET);
                if (!arc_copy_raw(srcfd, dstfd, hpos, (long)hd.mylen + (long)hd.clen))
                    fatal_lgha(LERR_READ_ERR);
                arc_pos += (long)hd.mylen + (long)hd.clen;
            }
        } else {
            pf_lseek(dstfd, arc_pos, PF_SEEK_SET);
            if (!arc_copy_raw(srcfd, dstfd, hpos, (long)hd.mylen + (long)hd.clen))
                fatal_lgha(LERR_READ_ERR);
            arc_pos += (long)hd.mylen + (long)hd.clen;
        }
        pf_lseek(srcfd, nextpos, PF_SEEK_SET);
    }
    pf_close(srcfd);
    /* keep dstfd open for caller if archive continues; close here and reopen?
       We return the fd? Caller finalizes via a global?  */
    *arccnt_io = arccnt;
    /* We keep dstfd open and return it as temp fd through negative? Instead
       store in globals is simpler; caller uses arcfile? */
    /* Note: callers expect temp fd. Use global setter below. */
    {
        extern int arc_tmp_fd;
        arc_tmp_fd = dstfd;
    }
    return dstfd;
}

int arc_tmp_fd = -1;

/* helper used by main for existing archive operations */
int arc_temp_handle(void) { return arc_tmp_fd; }
void arc_temp_close(void) { if (arc_tmp_fd >= 0) { pf_close(arc_tmp_fd); arc_tmp_fd = -1; } }
