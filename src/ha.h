#ifndef HA_H
#define HA_H

#include <stddef.h>

typedef unsigned char U8B;
typedef short S16B;
typedef unsigned short U16B;
typedef long S32B;
typedef unsigned long U32B;

#define VERSION "1.1g"
#define LOWVER  2
#define MYVER   2

enum { M_CPY = 0, M_ASC = 1, M_HSC = 2, M_UNK = 3, M_DIR = 14, M_SPECIAL = 15 };

#define T_DIR     1
#define T_SPECIAL 2
#define T_SKIP    3
#define T_REGULAR 4

#define MSDOSMDH 1
#define UNIXMDH  2

#define CU_CANRELAX 0x01
#define CU_RELAXED  0x02
#define CU_FUNC     0x04
#define CU_RMFILE   0x08
#define CU_RMDIR    0x10

#define F_32B  "ld"
#define FX_32B "lX"

/* global options / shared state */
extern char *myname;
extern int quiet;
extern int useattr;
extern int special;
extern int sloppymatch;
extern int skipemptypath;
extern int asc_maxcnt;
extern int asc_minlenlim;
extern int no_paths;      /* /e : do not use path names */
extern int overwrite_all; /* /o */
extern int option_attr_any; /* /a : allow hidden/system files */
extern int dos_names_mode; /* /8 : DOS 8.3 uppercase names and legacy timestamps */
extern int exit_code;

/* header fields used by main/archive */
typedef struct {
    unsigned char type;
    unsigned char ver;
    unsigned char rawtype;
    U32B clen;
    U32B olen;
    U32B time;
    U32B crc;
    char path[256];
    char name[256];
    unsigned mdilen;
    unsigned mylen;
    unsigned char mdtype;
    unsigned char attr;     /* derived DOS-compatible attribute byte */
    U16B attr16;            /* raw machine attribute/mode word */
    U16B uid;
    U16B gid;
    unsigned char deleted;  /* 0xFF tombstone record */
} Fheader;

#endif
