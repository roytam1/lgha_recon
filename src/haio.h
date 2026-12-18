#ifndef HAIO_H
#define HAIO_H

#include "ha.h"

#define BLOCKLEN 4096

extern unsigned char ib[];
extern unsigned char ob[];
extern int ibl, ibf, obl;
extern int out_blocklen;
extern U32B icnt, ocnt, totalsize;

#define getbyte() (ibl > 0 ? (--ibl, ib[ibf++]) : (bread(), (ibl > 0 ? (--ibl, ib[ibf++]) : -1)))
#define putbyte(c) { ob[obl++] = (unsigned char)(c); if (obl == out_blocklen) bwrite(); }
#define flush() bwrite()

#define CRCCALC  1
#define PROGDISP 2

extern U32B crc;

void setoutput(int fh, int mode, const char *name);
void setinput(int fh, int mode, const char *name);
void setinput_limit(long limit);
U32B getcrc(void);
void clearcrc(void);
void bread(void);
void bwrite(void);
void cpy_transfer(int infd, int outfd, int testmode, U32B len,
                  U32B *crc_out, int showprog);

#endif
