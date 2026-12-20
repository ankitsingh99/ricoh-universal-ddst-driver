# Ricoh Binary GDI Wire Protocol

**Implementation:** `rastertoricohgdi.c`, `gdi/ricoh_gdi.{h,c}`, `gdi/ricoh_jbig.{h,c}`  
**Evidence Level:** `E1_PROTOCOL_INFERRED` (unit & golden-fixture tested; awaiting physical SP 210SU report).

## Record Sizes & Framing (Big-Endian)
| Record | Magic | Fixed Size | Purpose |
| :--- | :--- | :--- | :--- |
| Job start | `GDIJ` | `120` bytes | Version `100`, copies, toner save, edge smoothing, collate, setup size, band lines (`256`), title |
| Setup | `GJET` | `168` bytes | Environment setup immediately after `GDIJ` |
| Page header | `GDIP` | `64` bytes | Paper, tray, media, aligned width, height, margins, page number, band count, paper size (µm) |
| Band header | `GDIB` | `32` bytes | Flags (`FIRST=1`, `LAST=2`), payload size, width, line count (`<= 256`) |
| Job end | `JIDG` | `4` bytes | Job trailer |
| Cancel | `GDIC CANCEL     ` | `16` bytes | Emitted on failure after `GDIJ` |

## Alignment & Compression
- Raster width is aligned up to 128-pixel boundary (`ricoh_gdi_align_width`).
- Each band is compressed with JBIG1 and zero-padded to `20 + ceil((len - 20) / 32) * 32` bytes.
