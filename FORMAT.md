# HA / LGHA archive format

The on-disk format is documented here. All multi-byte integers are
**little-endian**. LGHA writes HA version-2 archives with the standard
MS-DOS machine header and reads the wider set of HA headers used by
`Ha32.dll` and the Linux HA 0.999 port.

## Overall layout

```text
offset  size  contents
0       2     signature: 'H' 'A'  (0x48 0x41)
2       2     file count (U16)
4       ...   entry headers and payloads, back to back
```

* `file count` is the number of live archive entries, including files,
  directory entries and special entries (U16, maximum 65535). Tombstone
  records (raw type `0xFF`) are not counted.
* There is no archive footer, global CRC, or padding between entries.
* Each entry consists of a header followed immediately by `clen` bytes of
  compressed data. The next entry starts at the next byte after the payload.
* LGHA writes entries sequentially and truncates the archive at the logical end
  of the last entry, so the archive ends exactly after the last payload.
* The reader tolerates arbitrary machine-header lengths and unknown machine
  header types; writers do not create tombstones (delete/add rebuilds compact
  the archive), but tombstones may be present in foreign archives.

## Entry header

The fixed numeric part is 17 bytes, followed by variable strings and the
machine-specific header.

```text
offset  size  field
0       1     type byte: (version << 4) | method
1       4     compressed length (clen, U32)
5       4     original length (olen, U32)
9       4     CRC-32 of original data (crc, U32)
13      4     HA timestamp (time, U32)
17      n     path bytes, NUL-terminated
17+n    1     name bytes, NUL-terminated
...     1     machine header length (mdilen)
...     m     machine header bytes (mdilen bytes)
...     clen  compressed payload
```

For LGHA-written archives, `m = 2`, so the machine header is:

```text
...     1     mdilen = 2
...     1     mdtype = 1  (MSDOSMDH)
...     1     attr        (DOS attribute byte)
```

The total header length is therefore:

```text
header_len = 17 + strlen(path) + 1 + strlen(name) + 1 + 1 + mdilen
           = 20 + mdilen + len(path) + len(name)
```

For LGHA's default 2-byte header this is
`22 + strlen(path) + strlen(name)`.

### Type byte

The type byte is `(version << 4) | method`.

| Raw byte | Version | Method | Meaning |
|----------|---------|--------|---------|
| `0x20` | 2 | `0` | CPY (stored/raw) |
| `0x21` | 2 | `1` | ASC (arithmetic-coded LZ) |
| `0x22` | 2 | `2` | HSC (context-model arithmetic coding) |
| `0x2E` | 2 | `0xE` | DIR (directory entry) |
| `0x2F` | 2 | `0xF` | SPECIAL (Unix HA symlinks/FIFOs/devices; read/extracted but not written by LGHA) |
| `0xFF` | - | - | Tombstone: deleted entry record, not counted in the file count |

LGHA writes version `2` (`MYVER = 2`) and accepts version-2 entries with the
method identifiers above. Method `0xF` is not emitted by LGHA as a writer, but
the reader accepts and extracts special entries.

### Path and name

* Both strings are NUL-terminated. Path bytes contain the directory portion of
  the stored pathname, including the trailing directory separator when
  non-empty. Every path separator is stored as byte **`0xFF`**. The root
  directory has an empty path (a single NUL byte).
* `name` is the base filename without a directory separator.
* Default LGHA output preserves the original case and long form of names and
  paths. With `/8` the original LGHA convention applies: names are uppercased
  and directory scans use DOS 8.3 short names when available.
* The reader accepts the full fields used by this implementation (up to 255
  bytes per path/name) and does not uppercase preserved-case names unless `/8`
  is active.
* Example: a file `Sub Dir\Long Inner.TXT` stored with paths enabled has:
  * path bytes: `Sub Dir` followed by `FF 00` (`"Sub Dir\xFF\0"`)
  * name bytes: `Long Inner.TXT\0`
* Entries written with `/e` (no path names) have an empty path and only the
  base filename.
* Directory entries use the directory base name as `name` and store their
  parent path in `path`.

### Machine headers

The machine header starts with a 1-byte `mdilen` count, followed by exactly
`mdilen` bytes. The reader consumes all `mdilen` bytes for any type.

| `mdtype` | Name | `mdilen` | Machine bytes after `mdtype` |
|----------|------|----------|------------------------------|
| `1` | `MSDOSMDH` | 2 (minimum) | DOS attribute byte at `mi[1]`; LGHA writes exactly 2 |
| `2` | `UNIXMDH` | 7 (minimum) | mode/attr U16 LE at `mi[1..2]`, UID U16 LE at `mi[3..4]`, GID U16 LE at `mi[5..6]` |
| other | unknown | any | attributes fall back: directory method `0x2E` -> DOS directory `0x10`, otherwise file archive `0x20` |

For `MSDOSMDH` longer than 2 bytes, the first remaining byte is still the DOS
attribute and the rest is skipped. For `UNIXMDH` longer than 7 bytes, the first
7 fields are used and the rest is skipped. `mdilen = 0` is also tolerated and
uses fallback attributes.

### DOS attribute byte

The final byte of the 2-byte MS-DOS machine header is the DOS file attribute
byte:

| Bit | Mask | Meaning |
|-----|------|---------|
| 0 | `0x01` | Read-only |
| 1 | `0x02` | Hidden |
| 2 | `0x04` | System |
| 4 | `0x10` | Directory |
| 5 | `0x20` | Archive |

Directory entries have bit `0x10` set and method `0xE`; their `clen`, `olen`,
and `crc` fields are all zero. For `UNIXMDH`, the mode/attr word uses POSIX
type bits: `0x4000` directory, `0xA000` symlink, `0x1000` FIFO, `0x2000`
character device, `0x6000` block device, plus low permission bits (`07777`).
A directory is recognized by method `0x2E`, DOS attr `0x10`, or Unix mode
`0x4000`; other Unix special types are recognized from the mode bits.

### Unix special entries

Unix HA stores non-regular, non-directory files as method `0x2F` (`SPECIAL`)
with `UNIXMDH`. Their payloads use `clen == olen` and `crc == 0`:

| Unix type | Payload |
|-----------|---------|
| symlink (`0xA000`) | target path string, NUL-terminated (length includes the NUL) |
| FIFO (`0x1000`) | empty |
| char/block device (`0x2000`/`0x6000`) | native `dev_t` bytes (typically 4 bytes little-endian) |

On extraction, POSIX builds create real symlinks, FIFOs and device nodes.
Windows builds create symlinks when privileges/API support allow it and
otherwise fall back to a regular file containing the link target; FIFOs and
devices fall back to regular files with the raw payload rather than being
silently discarded.

### Tombstone records

Foreign archives (notably `Ha32.dll`) may contain records whose raw type byte
is `0xFF`. They still carry the normal fixed header, path/name, machine header
and payload lengths, but they represent deleted entries. They are skipped by
list/test/extract, excluded from the file count, and dropped when an archive
is rebuilt (add/update/fresh/delete).

## Lengths and payloads

* `olen` is the uncompressed data size in bytes (`0` for empty files and
  directories).
* `clen` is the number of compressed bytes stored immediately after the
  header. For CPY, `clen == olen` and the payload is the raw file contents.
* An empty regular file (`olen == 0`) is stored as a CPY entry with
  `clen = 0`, `olen = 0`, `crc = 0`, and no payload bytes.
* ASC and HSC payloads are self-contained arithmetic-coded streams; their
  decoders use `olen` to know when to stop. Stream generation/decoding is
  implemented in `src/asc.c`, `src/hsc.c`, `src/acoder.c`, and `src/swdict.c`.

## CRC-32

`crc` is the standard reflected IEEE 802.3 CRC-32 over the **uncompressed**
file bytes:

* polynomial (reversed): `0xEDB88320`
* initial value: `0xFFFFFFFF`
* final XOR: `0xFFFFFFFF`

It is stored as a 32-bit little-endian value. Empty data has CRC `0` in LGHA
archives; directory entries also store `crc = 0`.

## Timestamps

There are two timestamp conventions in HA archives. The `time` field is always
a 32-bit unsigned value.

### Standard HA / Unix timestamp (default; `Ha32.dll` and Linux HA)

`time` is a standard Unix `time_t` value: seconds since 1970-01-01 UTC. Listing
formats it in local time (`localtime`). Reading/extracting sets the file time
directly from this value. Writing converts the scanned file's standard
timestamp directly; for DOS packed timestamps, fields are converted through
the local timezone with `mktime`.

`UNIXMDH` entries always use this standard representation. On hosts where
DOS-packed timestamps have only 2-second resolution, readers still apply the
full `time_t` resolution available in the archive.

### Legacy LGHA timestamp (`/8` mode)

The original LGHA v1.1g stored MS-DOS-header timestamps with a bias:

```text
time = nominal_local_seconds_since_1970_01_01 + 0x3840
```

where `0x3840` is a 14400-second (4-hour) bias used by LGHA. The nominal
seconds value is computed from the local DOS date/time fields using LGHA's
HA calendar conversion. When listing or extracting in `/8` mode, LGHA
subtracts `0x3840` before formatting or converting back to a packed DOS
date/time.

Because this representation is ambiguous with standard `time_t` in a
2-byte `MSDOSMDH` header, `/8` selects the legacy interpretation while default
mode treats `MSDOSMDH` timestamps as standard `time_t`. Use `/8` to list or
extract archives produced by the original LGHA (or written by this program
with `/8`). DOS timestamps have 2-second resolution and a 1980–2107 range;
original LGHA conversion quirks outside that range are preserved in `/8`
mode.

## Entry ordering and reading

* Entries appear in the order they were added/scanned by the archiving
  operation. There is no required sort order.
* To read an archive, start at offset 4. For each live entry, read a header,
  skip its payload (`clen` bytes) to reach the next entry. Tombstone (`0xFF`)
  headers are parsed only to locate the next entry and are skipped.
* The reader accepts `MSDOSMDH`, `UNIXMDH`, arbitrary `mdilen`, unknown machine
  types with fallback attributes, and long preserved-case names. Writers emit
  the standard 2-byte MS-DOS machine header with `mdilen = 2`, `mdtype = 1`.
* Directory entries, empty files and special entries occupy a header and
  contribute to the `file count`; tombstone records do not.
* Old original LGHA readers expect uppercase 8.3 names and the legacy timestamp
  bias, so archives intended for `orig/LGHA.EXE` should be written with `/8`.

## Relationship to the original HA format

This container matches the HA v2 archive format documented by the original HA
project:

* `"HA"` signature and 16-bit entry count at the start of the archive;
* 17-byte numeric entry header with version/method byte, lengths, CRC and
  timestamp;
* NUL-terminated path/name strings with `0xFF` path separators (preserved case
  by default, uppercase 8.3 under `/8`);
* length-prefixed machine-specific information following the name, including
  `MSDOSMDH` (`mdtype = 1`, 2 bytes), `UNIXMDH` (`mdtype = 2`, 7 bytes:
  mode/uid/gid) and `0xFF` tombstone records;
* method IDs `0` CPY, `1` ASC, `2` HSC, `0xE` directory, `0xF` special
  (symlink/FIFO/device payloads as described above).

LGHA-specific details are the optional `/8` legacy uppercase/8.3 naming and
timestamp bias, its ASC tuning defaults (`/c`, `/l`), and its SFX command,
which prepends an embedded DOS SFX loader to an ordinary archive stream
without changing the archive format itself.
