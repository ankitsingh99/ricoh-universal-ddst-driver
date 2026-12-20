# Ricoh DDST v1 Wire Protocol

**Implementation:** `rastertoricohddst.c` (and legacy `rastertoricohjbig.c`)  
**Evidence Level:** `E3_PHYSICALLY_VERIFIED` on Ricoh SP 200 (maintainer) and Ricoh SP 203SFNw (`@o-sokhan`).

## Wire Sequence
1. UEL + PJL start: `\x1b%-12345X@PJL\r\n`
2. Job header (`TIMESTAMP`, `FILENAME`, `COMPRESS=JBIG`, `USERNAME`, `COVER=OFF`, `HOLD=OFF`, `PAGESTATUS=START`, `COPIES`, `MEDIASOURCE`, `MEDIATYPE=PLAINRECYCLE`, `DUPLEX`, optional `BINDING`).
3. Per page:
   - Pages 2+ repeat `PAGESTATUS=START`, `COPIES`, `MEDIASOURCE`, `MEDIATYPE`.
   - `PAPER`, `PAPERWIDTH`, `PAPERLENGTH`, `RESOLUTION`, `IMAGELEN=<bytes>`.
   - ITU-T T.82 JBIG1 BIE payload (`order = 0x03`, `options = 0x48`, `L0 = 128`).
   - `DOTCOUNT=<popcount>` + `PAGESTATUS=END` (triggers page eject).
4. Job trailer: `@PJL EOJ\r\n\x1b%-12345X\r\n`.

## Notes
- `pad_to_page` pads macOS `cgpdftoraster` `ImagingBoundingBox` rasters to full-page dimensions.
- `count_dots` uses `memcpy`-based 64-bit popcount (strict-aliasing-safe).
- A5/A6/JIS B5/Executive PJL names are `E1_PROTOCOL_INFERRED` on DDST hardware.
