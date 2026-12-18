#include <stdio.h>
#include <stdlib.h>
#include "ha.h"
#include "haio.h"
#include "platform.h"
#include "error.h"

#define CRCMASK 0xffffffffUL
#define CRCP    0xedb88320UL
#define uppdcrc(_crc, _c) _crc = (crctab[((int)(_crc) ^ (_c)) & 0xff] ^ ((_crc) >> 8))

int infile = -1, outfile = -1;
U32B crc;
U32B crctab[256];
unsigned char ib[BLOCKLEN], ob[32768];
int ibl = 0, ibf = 0, obl = 0;
int out_blocklen = BLOCKLEN;
U32B icnt = 0, ocnt = 0, totalsize = 0;

static int write_on = 0;
static int crctabok = 0;
static const char *outname = NULL, *inname = NULL;
static unsigned char r_crc = 0, w_crc = 0, r_progdisp = 0, w_progdisp = 0;
static long input_limit = -1;
static int input_eof = 0;
static unsigned char cbuf[0x79e0];

static void print_progress(U32B done, U32B total)
{
    U32B pct;
    if (total == 0) pct = 100;
    else pct = done * 100UL / total;
    if (pct >= 100) printf("100%%");
    else printf(" %02lu%%", (unsigned long)pct);
    fflush(stdout);
}

static void makecrctab(void)
{
    U16B i, j;
    U32B tv;

    for (i = 0; i < 256; i++) {
        tv = i;
        for (j = 8; j > 0; j--) {
            if (tv & 1) tv = (tv >> 1) ^ CRCP;
            else tv >>= 1;
        }
        crctab[i] = tv;
    }
    crctabok = 1;
}

void setoutput(int fh, int mode, const char *name)
{
    outname = name;
    write_on = (fh >= 0);
    obl = 0;
    ocnt = 0;
    out_blocklen = BLOCKLEN;
    outfile = fh;
    w_crc = (unsigned char)(mode & CRCCALC);
    if (w_crc) {
        if (!crctabok) makecrctab();
        crc = CRCMASK;
    }
    w_progdisp = (unsigned char)(mode & PROGDISP);
}

void setinput(int fh, int mode, const char *name)
{
    inname = name;
    ibl = 0;
    ibf = 0;
    icnt = 0;
    infile = fh;
    input_limit = -1;
    input_eof = 0;
    r_crc = (unsigned char)(mode & CRCCALC);
    if (r_crc) {
        if (!crctabok) makecrctab();
        crc = CRCMASK;
    }
    r_progdisp = (unsigned char)(mode & PROGDISP);
}

void setinput_limit(long limit)
{
    input_limit = limit;
}

U32B getcrc(void)
{
    return crc ^ CRCMASK;
}

void clearcrc(void)
{
    crc = CRCMASK;
}

void bread(void)
{
    register S16B i;
    register unsigned char *ptr;
    int want = BLOCKLEN;

    if (input_eof) {
        ibl = 0;
        ibf = 0;
        return;
    }
    if (input_limit >= 0) {
        if (input_limit <= 0) want = 0;
        else if (input_limit < want) want = (int)input_limit;
    }
    if (want == 0) {
        ibl = 0;
        ibf = 0;
    } else {
        ibl = pf_read(infile, ib, (unsigned)want);
        if (ibl < 0) {
            fatal_lgha(LERR_READ_ERR);
        }
        ibf = 0;
        if (input_limit > 0) input_limit -= ibl;
    }
    if (ibl == 0) input_eof = 1;
    if (ibl > 0) icnt += (U32B)ibl;
    if (r_progdisp) {
        print_progress(icnt, totalsize);
    }
    if (ibl && r_crc) {
        for (i = 0, ptr = ib; i < ibl; ++i) {
            uppdcrc(crc, *(ptr++));
        }
    }
}

void cpy_transfer(int infd, int outfd, int testmode, U32B len,
                  U32B *crc_out, int showprog)
{
    U32B rem = len, done = 0;
    U32B c = CRCMASK;
    unsigned char *ptr;
    int i;
    if (!crctabok) makecrctab();
    for (;;) {
        if (showprog) print_progress(done, len);
        if (rem == 0) break;
        {
            U32B chunk = (rem > 0x79e0UL) ? 0x79e0UL : rem;
            int got = 0;
            rem -= chunk;
            done += chunk;
            while ((U32B)got < chunk) {
                int r = pf_read(infd, cbuf + got, (unsigned)(chunk - (U32B)got));
                if (r <= 0) fatal_lgha(LERR_READ_ERR);
                got += r;
            }
            for (i = 0, ptr = cbuf; (U32B)i < chunk; ++i) {
                uppdcrc(c, *(ptr++));
            }
            if (!testmode) {
                int w = pf_write(outfd, cbuf, (unsigned)chunk);
                if ((U32B)w != chunk) fatal_lgha(LERR_WRITE_ERR);
            }
        }
    }
    *crc_out = c ^ CRCMASK;
}

void bwrite(void)
{
    register S16B i;
    register unsigned char *ptr;

    if (obl) {
        if (write_on) {
            if (pf_write(outfile, ob, (unsigned)obl) != obl) {
                fatal_lgha(LERR_WRITE_ERR);
            }
        }
        if (w_progdisp) {
            print_progress(ocnt, totalsize);
        }
        ocnt += (U32B)obl;
        if (w_crc) {
            for (i = 0, ptr = ob; i < obl; ++i) {
                uppdcrc(crc, *(ptr++));
            }
        }
        obl = 0;
    }
}
