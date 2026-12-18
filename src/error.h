#ifndef ERROR_H
#define ERROR_H

#define ERR_UNKNOWN  1
#define ERR_NOTIMP   2
#define ERR_ARCOPEN  3
#define ERR_MEM      4
#define ERR_NOHA     5
#define ERR_WRITE    6
#define ERR_READ     7
#define ERR_INT      8
#define ERR_NOFILES  9
#define ERR_REMOVE   10
#define ERR_INVSW    11
#define ERR_TOONEW   12
#define ERR_TOOOLD   13
#define ERR_UNKMET   14
#define ERR_SEEK     15
#define ERR_OPEN     16
#define ERR_MKDIR    17
#define ERR_CRC      18
#define ERR_WRITENN  19
#define ERR_STAT     20
#define ERR_DIROPEN  21
#define ERR_CORRUPTED 22
#define ERR_SIZE     23
#define ERR_HOW      24
#define ERR_RDLINK   25
#define ERR_MKLINK   26
#define ERR_MKFIFO   27

/* LGHA numeric error codes used by its error routine */
#define LERR_READ_ERR     3
#define LERR_WRITE_ERR    4
#define LERR_ARCHIVE_NF   5
#define LERR_INVALID_ARC  6
#define LERR_ARC_ERROR    7
#define LERR_NOTHING_ADD  8
#define LERR_COPY_TMP     9
#define LERR_OPEN_TMP     10
#define LERR_MEM          2
#define LERR_INTERRUPTED  27

extern int inerror;
extern int lasterror;

void error(int fatal, int number, ...);
void fatal_lgha(int code);

#endif
