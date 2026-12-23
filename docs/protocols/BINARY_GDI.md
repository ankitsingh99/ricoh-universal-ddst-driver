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

## Observed SP C240SF Variant (`05ca:042a`, `E1_PROTOCOL_INFERRED`)
Observed from Windows `.prn` captures (mono text test page, A4, 27 bands, `YD=6816`, `GJET` unchanged):

| Setting | Header Field | Observed Value | Effect |
| :--- | :--- | :--- | :--- |
| Gradation: `Speed` (`Velocità`) | `GDIJ +0x21` | `0x00` | `XD = 4768` (`0x12a0`) in `GDIP`, `GDIB`, and JBIG1 BIH |
| Gradation: `Standard` | `GDIJ +0x21` | `0x01` | `XD = 9536` (`0x2540`) in `GDIP`, `GDIB`, and JBIG1 BIH |
| Gradation: `Fine` (Quality) | `GDIJ +0x21` | `0x03` | `XD = 19072` (`0x4a80`) in `GDIP`, `GDIB`, and JBIG1 BIH |
| Economy Color: Off / On | `GDIJ +0x0c` | `0x00` / `0x01` | `GJET`, `GDIP`, and all 27 `GDIB` bands remain byte-identical |

Additional differences vs. SP 210SU: `GDIJ +0x08=0x0001`, `GDIP +0x10..+0x1f` filled with eight `0x0064` values, JBIG1 `OPTIONS=0x40` (vs. `0x48`), and last band BIH `YD=158` vs. `GDIB` band height `160`. Color-plane encoding is not yet captured.
