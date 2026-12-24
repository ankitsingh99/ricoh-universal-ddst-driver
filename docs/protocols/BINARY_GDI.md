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
Observed from Windows `.prn` captures (A4, `YD=6816`, `GDIJ +0x08=0x0001`, `GDIP +0x10..+0x1f` filled with eight `0x0064` values, JBIG1 `OPTIONS=0x40` vs. `0x48`):

| Setting | Header Field | Observed Value | Effect |
| :--- | :--- | :--- | :--- |
| Gradation: `Speed` (`Velocità`) | `GDIJ +0x21` | `0x00` | `XD = 4768` (`0x12a0`) in `GDIP`, `GDIB`, and JBIG1 BIH |
| Gradation: `Standard` | `GDIJ +0x21` | `0x01` | `XD = 9536` (`0x2540`) in `GDIP`, `GDIB`, and JBIG1 BIH |
| Gradation: `Fine` (Quality) | `GDIJ +0x21` | `0x03` | `XD = 19072` (`0x4a80`) in `GDIP`, `GDIB`, and JBIG1 BIH |
| Economy Color (toner save): Off / On | `GDIJ +0x0c` | `0x00` / `0x01` | No pixel change on B/W text captures (`+0x18=0x00`); on color-target captures (`+0x18=0x01`), screens output down (Black `100%` -> `16.4%`, band 0 text `-83%`) |
| Duplex Off / On | `GDIJ +0x10` | `0x00` / `0x02` | Matches all 5 duplex captures vs. `disabled` (distinct from SP 210SU collate bit `0x08`); 1-page flip-edge variants are otherwise identical |
| Job mode / color-target flag | `GDIJ +0x18` | `0x00` / `0x01` | `0x00` on B/W text captures; `0x01` on all `color_test_target` captures (exact semantics pending full 4-plane color capture) |
| CMYK separation mask | `GJET +0x94..+0x97` | `01 01 01 01` | 4-byte enable mask in **`K, C, M, Y`** order (`+0x94=K`, `+0x95=C`, `+0x96=M`, `+0x97=Y`) |
| `Utilizza ICM` | — | unchanged | Byte-identical to baseline (aside from `GDIJ +0x16..+0x17` job tick) |

Additional framing notes:
- Last band of standard 27-band A4 pages has BIH `YD=158` vs. `GDIB` band height `160`.
- `Booklet` emits 2 `GDIP` pages (**Page 2 first**, blank with `GDIP +0x21=0x2d`; then **Page 1** with `GDIP +0x21=0x05`), each carrying 28 `GDIB` bands (last band height `81`, total `6993` lines) while `GDIP +0x36..+0x37=0x001a` (`26`).
- All `test-files-color-1.zip` captures so far contain a single `P=1` JBIG1 stream whose decoded CMYK/RGB bars match grayscale luminance (`Magenta` matches `Gray 60%`). True 4-plane CMYK wire encoding is not yet captured.
