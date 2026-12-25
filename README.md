# LGHA — HA-compatible archiver (C89 reconstruction)

This repository contains a C89 reconstruction of **LGHA archiver v1.1g**
(`lgha.exe`), a DOS archiver by Lyapko George based on HA v0.999c by
Harri Hirvola.

The program reads and writes the HA archive format, implements the CPY, ASC and
HSC methods, and reproduces the command-line and DOS-oriented behaviour of the
original `orig/LGHA.EXE`. By default it preserves filename case and long names
and uses standard HA/Unix timestamps compatible with `Ha32.dll` and the Linux
HA 0.999 port. The `/8` switch restores the original LGHA behaviour: uppercase
DOS 8.3 short names and legacy `+0x3840` timestamps. The reader also accepts
foreign machine headers, `0xFF` tombstone records, Unix special-file entries
and arbitrary machine-header lengths.

## Building

A GNU `Makefile` is provided for MinGW-w64:

```sh
mingw32-make
```

or `make` where GNU make is available. The target is `lgha.exe`, built with
strict C89 flags. The sources also compile with MSVC6 when treated as C
(`cl /TC ...`; see `src/platform.c` for the Windows platform layer).

## Usage

```text
lgha <command> [/|-<switch>] archive [@list] [mask..] [path\]
```

Options may use `/` or `-` as their prefix. A bare `/` or `-` is ignored, and
`--` (or `/-`) ends option parsing so later arguments can begin with `-` or
`/`.

### Commands

| Command | Meaning |
|---------|---------|
| `a` | Add files to the archive |
| `f` | Freshen files: replace archive entries that are older than the files on disk |
| `u` | Update files: add new files and replace older archive entries |
| `d` | Delete matching files from the archive (remove the archive when it becomes empty) |
| `t` | Test archive entries (decode and verify CRC without writing files) |
| `l` | List archive contents |
| `e` | Extract files without stored path names |
| `x` | Extract files with stored path names |
| `s` | Convert an archive to a self-extracting `.EXE` |

### Switches

| Switch | Meaning |
|--------|---------|
| `0`, `1`, `2` | Select method: `0` CPY, `1` ASC, `2` HSC. Multiple method switches are accepted; without a forced method LGHA tries ASC/HSC automatically. |
| `r` | Recurse through subdirectories while adding |
| `f` | Full listing: include stored path names |
| `m` | Move files: remove source files after adding |
| `e` | Do not store or restore path names |
| `q` | Quiet operation |
| `t` | Touch files on extraction (use current time instead of archive time) |
| `a` | Allow any file attribute when scanning (include hidden/system files) |
| `o` | Overwrite existing files without asking |
| `x<mask>` | Exclude files matching `<mask>` |
| `x@<list>` | Read exclusion masks from a list file |
| `p` | Pause every screenful (24 lines) and wait for a key |
| `d` | Store directory entries as well as files |
| `w<path>` | Prefix for temporary archive files |
| `c<number>` | ASC packing search depth / maximum match count (default 1024) |
| `l<number>` | ASC minimal distance limit (default 8192) |
| `8` | DOS 8.3 mode: uppercase 8.3 short names (using `cAlternateFileName` when available), uppercase archive/pattern arguments, and legacy LGHA `+0x3840` timestamp handling for MS-DOS-header entries. Without `/8`, paths and names keep their original case/long forms and standard `time_t` timestamps are used. |

Arguments:

* `@list` reads include masks from a list file, one entry per DOS line. See
  `@LIST.TXT` in the built-in help for an example.
* A final argument ending in `\` is treated as an extraction destination
  prefix rather than a mask.
* Wildcard matching is LGHA's own matcher rather than `cmd.exe` expansion.
  The built-in help describes its behavior (for example patterns such as
  `*t*.*n`).

The built-in help is shown for no arguments or an invalid command/switch:

```text
lgha
lgha /?
```

## Archive format

The on-disk format is documented in [FORMAT.md](FORMAT.md). LGHA writes HA
version-2 archives with the standard 2-byte MS-DOS machine header
(`mdtype = 1`, followed by the DOS attribute byte). The default writer stores
standard `time_t` timestamps and preserves filename case; `/8` writes legacy
LGHA DOS timestamps. The reader accepts both formats as well as Unix HA
(`UNIXMDH`) machine headers, tombstone records, arbitrary header lengths and
special-file entries.

## Differences between original HA and LGHA

LGHA is based on HA v0.999c, but it is not a drop-in clone of the original HA
command-line program. Both use the same archive container and compression
methods, while LGHA adds DOS-specific conveniences and changes several
interfaces and defaults.

| Area | Original HA (v0.999c) | LGHA v1.1g |
|------|----------------------|------------|
| Author / version | Harri Hirvola, HA 0.999 beta | Lyapko George, LGHA 1.1g (based on HA 0.999c) |
| Command-line style | Single command string with attached switches, e.g. `ha asrq arc files` | Separate command and `/`/`-` switches, e.g. `lgha a /r /q ARC.HA *.*` |
| Commands | `a`, `e`, `x`, `l`, `d`, `f`, `u`, `t` | Same commands plus `s` to create a self-extracting `.EXE` |
| Method selection | Tries requested/all methods on the whole file and keeps the smallest result | Default heuristic: for small files tries ASC and HSC in memory and keeps the smaller; for files larger than `0xC000` bytes samples `0x6000` bytes around the midpoint; falls back to CPY if compression does not shrink the file |
| ASC tuning | Fixed source constants (`MINLENLIM = 4096`) | Runtime `/c` (default 1024) and `/l` (default 8192) switches; ASC decoder uses a `0x8000` dictionary ring while the encoder retains the original `0x7CF2` ring |
| Special files | `s` switch includes/finds special files | No special-file creation switch; `s` is the SFX command, but the reader accepts method ID `0x2F` entries (Unix symlinks/FIFOs/devices) and extracts them best-effort |
| Attributes | `a` switch controls whether stored attributes are applied when extracting; `s` controls inclusion of hidden/system files | `/a` allows hidden/system files to be added; extraction restores the stored DOS attributes automatically (unless overridden by the operation) |
| Overwrite handling | `y` assumes yes to questions | `/o` overwrites existing files; interactive overwrite prompts support `y`, `n`, `a` (all) and `q` (quit); SFX output has its own overwrite prompt |
| Exclusions | No exclusion switch | `/x<mask>` and `/x@<list>` exclude files from operations |
| List files | Not supported from the command line | `@list` mask files are supported for include and exclude masks |
| Temporary files | Fixed temporary name in the current directory | `/w<path>` chooses the temporary file prefix/path |
| Paging | No pause option | `/p` pauses after every 24 lines |
| Extraction path | No destination-prefix argument | A trailing `\` argument sets an extraction destination prefix |
| Directory handling | `d` switch stores directories | `/d` stores directory entries; `/r` recurses; `/e` strips path names |
| Names and case | Platform-native case and long names | Default preserves case and long names (appends lowercase `.ha` when no extension is given); `/8` selects DOS 8.3 uppercase short names and legacy uppercase archive arguments (appends `.HA`) |
| Timestamps | Standard HA `time_t` (Ha32/Linux) | Default writes/reads standard `time_t`; `/8` uses LGHA's `+0x3840` local wall-clock bias on MS-DOS-header entries |
| Mach headers / special files | `UNIXMDH` on Unix; `s` handles symlinks, FIFOs and devices | Reads arbitrary machine-header lengths, `MSDOSMDH`, `UNIXMDH`, fallback attributes for unknown types, `0xFF` tombstones and Unix special entries; writer emits the 2-byte MS-DOS header |
| List output | Original HA column/format layout | LGHA-specific `filename / original / compressed / rate / date / time / rhsdam / CRC-32` layout, with `/f` showing stored paths |
| Progress/messages | Original HA message format | LGHA-specific `Packing`/`Unpacking`/`Storing` progress and final ratio output |

### Compatibility notes

* **Archive compatibility:** Both programs use the HA `"HA"` archive signature,
  version-2 headers, method IDs CPY/ASC/HSC/`0xE`/`0x2F`, CRC-32 and the
  MS-DOS machine header (`mdilen = 2`, `mdtype = 1`, attribute byte). Default
  archives use standard HA/Unix timestamps and preserved-case names and are
  readable by `Ha32.dll` and the Linux HA 0.999 port. `/8` archives use the
  original LGHA DOS 8.3/uppercase and timestamp encoding and are byte-compatible
  with `orig/LGHA.EXE`, subject to the ASC `/c`/`/l` tuning noted above.
* **Filename handling:** By default stored names and paths preserve their
  original case and long form; path separators are represented by byte `0xFF`
  in headers. With `/8`, directory scans use DOS 8.3 short names (when the host
  provides them), stored names and arguments are uppercased. Wildcard matching
  is ASCII case-insensitive in both modes.
* **Timestamps:** Default archives use standard Unix/HA `time_t` values
  (local-time based DOS fields are converted through `mktime`/`localtime`, as
  in `Ha32.dll` and Linux HA). `UNIXMDH` entries always use standard `time_t`.
  With `/8`, MS-DOS-header entries use LGHA's legacy `+0x3840` (4-hour) bias;
  see [FORMAT.md](FORMAT.md) for the exact encoding. Use `/8` when listing or
  extracting an archive written by the original LGHA or by `/8` itself.
* **Foreign headers and tombstones:** The reader consumes the full `mdilen`
  bytes (not just a fixed prefix). It understands `MSDOSMDH` (`1`),
  `UNIXMDH` (`2`: mode, uid, gid) and falls back to directory/file DOS
  attributes for unknown types. Entries with raw type byte `0xFF` are
  tombstones: they are skipped when listing, testing or extracting, excluded
  from the archive file count, and dropped/compacted during add/update/fresh/
  delete rebuilds.
* **Special entries:** Unix archives may store symlinks, FIFOs and character/
  block devices as method `0x2F` entries with `UNIXMDH` metadata. The reader
  lists and tests them and extracts them on POSIX as native special files; on
  Windows, symlinks are created when permitted or fall back to a regular file
  containing the link target, and unsupported device/FIFO types fall back to
  regular files instead of being skipped as empty regular entries.
* **CRC:** Both use IEEE CRC-32 over uncompressed data, stored little-endian;
  CRC is `0` for empty files, directory entries and special entries.
* **Compression payloads:** CPY is raw data; ASC is the arithmetic-coded
  sliding-window method; HSC is the context-model arithmetic method. The
  stream layouts are implemented in `src/acoder.c`, `src/swdict.c`,
  `src/asc.c`, and `src/hsc.c`.

## Source layout

| File | Role |
|------|------|
| `src/main.c` | CLI parsing, commands, prompts, listing, extraction, SFX |
| `src/archive.c` | Archive header reading/writing, rebuild logic, method selection |
| `src/misc.c` | Paths, masks, wildcard matching, directory scans, date conversion |
| `src/platform.c` | OS file, attribute, timestamp and directory APIs |
| `src/haio.c` | Buffered I/O, CRC, progress output |
| `src/cpy.c`, `src/asc.c`, `src/hsc.c`, `src/acoder.c`, `src/swdict.c` | Codecs |
| `src/help_data.h`, `src/sfx_data.h` | Embedded help text and SFX stub |
| `orig/` | Original DOS reference binary, listing and HA source tree |

The original HA source under `orig/ha_src/` carries the GNU General Public
License (see `orig/ha_src/COPYING`).
