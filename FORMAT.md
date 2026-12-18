# HA / LGHA archive format

This document describes the on-disk format read and written by LGHA v1.1g.
All multi-byte integers are **little-endian**. The format is compatible with
HA version-2 archives using the standard MS-DOS machine header.

## Overall layout

```text
offset  size  contents
0       2     signature: 'H' 'A'  (0x48 0x41)
2       2     file count (U16)
4       ...   entry headers and payloads, back to back
```

* `file count` is the number of archive entries, including files, directory
  entries and special entries (U16, maximum 65535).
* There is no archive footer, global CRC, or padding between entries.
* Each entry consists of a header followed immediately by `clen` bytes of
  compressed data. The next entry starts at the next byte after the payload.
* LGHA writes entries sequentially and truncates the archive at the logical end
  of the last entry, so the archive ends exactly after the last payload.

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

For LGHA, `m = 2`, so the machine header is:

```text
...     1     mdilen = 2
...     1     mdtype = 1  (MSDOSMDH)
...     1     attr        (DOS attribute byte)
```

The total header length is therefore:

```text
header_len = 17 + strlen(path) + 1 + strlen(name) + 1 + 1 + 2
           = 22 + strlen(path) + strlen(name)
```

(Equivalently, `20 + mdilen + len(path) + len(name)`.)

### Type byte

The type byte is `(version << 4) | method`.

| Raw byte | Version | Method | Meaning |
|----------|---------|--------|---------|
| `0x20` | 2 | `0` | CPY (stored/raw) |
| `0x21` | 2 | `1` | ASC (arithmetic-coded LZ) |
| `0x22` | 2 | `2` | HSC (context-model arithmetic coding) |
| `0x2E` | 2 | `0xE` | DIR (directory entry) |
| `0x2F` | 2 | `0xF` | SPECIAL (reserved; LGHA does not create these) |

LGHA writes version `2` (`MYVER = 2`) and accepts version-2 entries with these
method identifiers. Method `0xF` is reserved for HA special entries and is not
emitted by LGHA.

### Path and name

* Both strings are stored in uppercase ASCII (`A`-`Z`, digits and punctuation).
* `path` is the directory portion of the stored pathname, including the
  trailing directory separator when non-empty. Every `\` path separator is
  stored as byte **`0xFF`**. The root directory has an empty path (a single
  NUL byte).
* `name` is the base filename without a directory separator.
* Both strings are terminated by a single NUL (`0x00`) byte.
* Example: a file `SUB\FILE.TXT` stored with paths enabled has:
  * path bytes: `53 55 42 FF 00` (`"SUB\xFF\0"`)
  * name bytes: `46 49 4C 45 2E 54 58 54 00` (`"FILE.TXT\0"`)
* Entries written with `/e` (no path names) have an empty path and only the
  base filename.
* Directory entries use the directory base name as `name` and store their
  parent path in `path`.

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
and `crc` fields are all zero.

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

The 32-bit `time` field uses LGHA's HA timestamp representation:

```text
time = nominal_local_seconds_since_1970_01_01 + 0x3840
```

where `0x3840` is a 14400-second (4-hour) bias used by LGHA. The nominal
seconds value is computed from the local DOS date/time fields using LGHA's
HA calendar conversion. When listing or extracting, LGHA subtracts `0x3840`
before formatting or converting back to a packed DOS date/time.

Because DOS timestamps are packed with a 2-second resolution and a 1980–2107
year range, dates outside the normal DOS range are subject to the original
LGHA conversion quirks (for example, pre-1980 and far-future values may wrap
or fail to set). Valid timestamps are preserved to two-second precision.

## Entry ordering and reading

* Entries appear in the order they were added/scanned by the archiving
  operation. There is no required sort order.
* To read an archive, start at offset 4, read `count` entries; after reading a
  header, skip `clen` bytes to reach the next entry.
* The LGHA reader expects the standard 2-byte MS-DOS machine header
  (`mdilen = 2`, `mdtype = 1`). Archives using a different machine header
  layout are not supported by this reconstruction.
* Directory entries and empty files still occupy a header and contribute to
  the `file count`.

## Relationship to the original HA format

This container matches the HA v2 archive format documented by the original HA
project:

* `"HA"` signature and 16-bit entry count at the start of the archive;
* 17-byte numeric entry header with version/method byte, lengths, CRC and
  timestamp;
* NUL-terminated uppercase path/name strings with `0xFF` path separators;
* length-prefixed machine-specific information following the name;
* method IDs `0` CPY, `1` ASC, `2` HSC, `0xE` directory, `0xF` special;
* a 2-byte MS-DOS machine header consisting of type `1` (`MSDOSMDH`) and the
  DOS attribute byte.

LGHA-specific details are the timestamp conversion/bias above, its ASC
tuning defaults (`/c`, `/l`), and its SFX command, which prepends an embedded
DOS SFX loader to an ordinary archive stream without changing the archive
format itself.
