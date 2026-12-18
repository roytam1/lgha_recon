CC ?= gcc
CFLAGS ?= -std=c89 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0500
LDFLAGS ?=

SRC = src/main.c src/platform.c src/misc.c src/error.c src/haio.c \
      src/archive.c src/acoder.c src/swdict.c src/asc.c src/hsc.c src/cpy.c
HDR = $(wildcard src/*.h)
OBJ = $(SRC:.c=.o)

all: lgha.exe

lgha.exe: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDFLAGS)

$(OBJ): $(HDR)

.c.o:
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	-rm -f $(OBJ) lgha.exe
