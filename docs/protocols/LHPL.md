# Ricoh LHPL Wire Protocol

**Implementation:** `rastertoricohlhpl.c`, `jbig/jbig85.*`, `jbig/jbig_ar.*` (vendored GPL JBIG-KIT 2.1)  
**Evidence Level:** `E4_INDEPENDENTLY_REPRODUCED` on Lenovo LJ2268 (`17ef:5439`); `E2_COMMUNITY_REPORTED` on Ricoh SP 150 / SP 150SU.

## Wire Sequence
1. PJL header (`@PJL JOB NAME=PRINTER`, sanitized `JOBATTR=USR:` / `DOC:`, `DATE`, `TIME`, `DUPLEX=OFF`, `BITSPERPIXEL=1`, `COPIES`, `RESOLUTION`, `RENDERMODE=GRAYSCALE`, `@PJL ENTER LANGUAGE=LHPL`).
2. 64-byte `@sj` frame (`\x1bLH@sj`, version `0x0001`, 16-bit LE copies, XOR checksum at byte 63).
3. Per page:
   - 64-byte `@sp` frame (`\x1bLH@sp`, flags `0x0102`, 32-bit LE width/height/uncompressed/compressed/compressed-repeat, 16-bit LE resolution at offset 42, physical page size in `0.1 mm` units at offsets 44/46, XOR checksum at byte 63).
   - JBIG T.85 single-progression stream (`JBG_LRLTWO`, `L0 = 128`, `MX = 8`), preceded by `128` blank top-padding scanlines.
   - 64-byte `@ep` frame (`\x1bLH@ep`, XOR checksum at byte 63).
4. Trailer: `@PJL EOJ\r\n\x1b%-12345X\r\n`.

## Quirks
- Narrower paper (e.g., A5) is shifted right by half the width delta relative to A4 (`2100` in `0.1 mm`).
- Connect Lenovo LJ2268 directly to a host USB port on Linux (unpowered hubs may trigger `error -71`).
