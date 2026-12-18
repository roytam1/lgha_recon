#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "ha.h"
#include "error.h"
#include "misc.h"

int inerror = 0;
int lasterror = 0;

static const char *error_string[] = {
    "Error in error handling !!!",
    "Unknown error",
    "Command %c not implemented",
    "Could not open archive %s",
    "Out of memory in %s",
    "%s is not a HA archive",
    "Write error on %s",
    "Read error on %s",
    "Got signal %d",
    "No files found",
    "Could not remove %s",
    "Invalid switch %c",
    "Archive needs newer version of HA",
    "Archive made with unsupported version",
    "Unknown compression method %d",
    "Lseek error in %s",
    "Could not open file %s",
    "Could not make directory %s",
    "CRC error",
    "Write error",
    "Could not get file status for %s",
    "Could not open directory %s",
    "Archive corrupted !",
    "Wrong size for %s",
    "Don't know how to handle %s",
    "Could not read symlink %s",
    "Could not link %s to %s",
    "Could not make fifo %s"
};

void fatal_lgha(int code)
{
    fflush(stdout);
    fflush(stderr);
    /*
       LGHA's error routine prints a leading blank line and then one of a
       small set of messages.  For codes that are only used internally the
       text matches its other messages.
    */
    printf("\n");
    switch (code) {
      case LERR_WRITE_ERR:
        printf("Write error.Disk full?\n");
        break;
      case LERR_READ_ERR:
        printf("Reading error\n");
        break;
      case LERR_MEM:
        printf("Not enough memory\n");
        break;
      case LERR_OPEN_TMP:
        printf("Can't open temporary file\n");
        break;
      case LERR_COPY_TMP:
        printf("Can't copy temporary file to target archive\n");
        break;
      case LERR_INTERRUPTED:
        printf("Interrupted by user\n");
        break;
      case LERR_ARCHIVE_NF:
        printf("Archive: %s not found\n", arc_filename());
        break;
      case LERR_INVALID_ARC:
        printf("%s is not valid HA-archive\n", arc_filename());
        break;
      case LERR_ARC_ERROR:
        printf("Error in archive\n");
        break;
      case LERR_NOTHING_ADD:
        printf("Nothing to add\n");
        break;
      default:
        printf("Error %d\n", code);
        break;
    }
    fflush(stdout);
    cu_do(NULL);
    exit(code);
}

void error(int fatal, int number, ...)
{
    va_list argptr;

    fflush(stdout);
    if (inerror) {
        fprintf(stderr, "\n%s: ", myname);
        fprintf(stderr, "%s", error_string[0]);
        fprintf(stderr, "\n");
        fflush(stderr);
        exit(inerror);
    }
    if (number < 0 || number >= (int)(sizeof(error_string)/sizeof(error_string[0])))
        number = ERR_UNKNOWN;
    inerror = number;
    fprintf(stderr, "\n%s: ", myname);
    va_start(argptr, number);
    vfprintf(stderr, error_string[number], argptr);
    va_end(argptr);
    fprintf(stderr, "\n");
    fflush(stderr);
    if (!fatal) {
        lasterror = inerror;
        inerror = 0;
        return;
    }
    cu_do(NULL);
    exit(number);
}
