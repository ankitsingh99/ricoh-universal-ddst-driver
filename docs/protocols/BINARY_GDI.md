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
| Economy Color (toner save): Off / On | `GDIJ +0x0c` | `0x00` / `0x01` | Screens output down when `GDIJ +0x18=0x01` |
| Copies | `GDIJ +0x0a..+0x0b` | `uint16_t` BE | Verified with `1`, `10`, and `456` copies (matches SP 210SU) |
| Job timestamp | `GDIJ +0x14..+0x17` | 2 × `uint16_t` BE | Date: `(day<<11)\|(month<<7)\|(year-1980)`; Time: `(sec<<10)\|((min&0x1f)<<5)\|hour` (`minute` truncated to 5 bits) |
| Duplex Off / On | `GDIJ +0x10` | `0x00` / `0x02` | All 4 duplex modes emit **back-side first** (`2, 1, 4, 3`) |
| Duplex page flags | `GDIP +0x21` | `0x01` / `0x05` / `0x0d` / `0x2d` | Simplex=`0x01`, front=`0x05`, back=`0x0d`, blank back=`0x2d` (`|0x20`) |
| Color / mono job flag | `GDIJ +0x18` | `0x00` / `0x01` | `0x00` = 1-plane mono, `0x01` = 4-plane **`K, C, M, Y`** color |
| CMYK separation mask | `GJET +0x94..+0x97` | `01 01 01 01` | 4-byte enable mask in **`K, C, M, Y`** order (`+0x94=K`, `+0x95=C`, `+0x96=M`, `+0x97=Y`) |
| 4-plane band payload lengths | `GDIB +0x08..+0x17` | 4 × `uint32_t` BE | **`K_len, C_len, M_len, Y_len`**; payloads follow the 32B `GDIB` header back-to-back |
| `Utilizza ICM` / `Use ICM` | — | — | Byte count drops in `std_icm_on` (`170,980 B` vs `463,516 B`) due to host-side color profile screening |

### Observed Paper Tab Codes (`GDIP +0x08..+0x0a`, `test-files-paper.zip`)
All 23 captures parsed cleanly (`exact=True`, `JIDG` trailer present). All 14 `paper-type` and both `input-tray` captures have byte-identical `GDIB` payloads to the baseline, confirming tray and media type are pure header metadata.

- **Paper Size (`GDIP +0x08` — matches Windows `wingdi.h` `DMPAPER_*` IDs):**
  | Size | Code | Dimensions (`GDIP +0x38..+0x3f`) | Standard `XD × YD` | Bands | Last Band (`bh` / BIH `YD`) |
  | :--- | :---: | :--- | :--- | :---: | :--- |
  | Letter | `0x01` (`DMPAPER_LETTER`) | `215,900 × 279,400 µm` | `9856 × 6402` | `25` | `258` / `256` |
  | Legal | `0x05` (`DMPAPER_LEGAL`) | `215,900 × 355,600 µm` | `9856 × 8202` | `33` | `10` / `8` |
  | A4 | `0x09` (`DMPAPER_A4`) | `209,974 × 296,926 µm` | `9536 × 6816` | `27` | `160` / `158` |
  | A5 | `0x0b` (`DMPAPER_A5`) | `147,998 × 209,974 µm` | `6592 × 4762` | `19` | `154` / `152` |
  - `Print On` and `Fit to Print Size` are applied host-side (cropping/scaling the raster) and emit the target physical paper code with no extra wire flag.
  - Other UI sizes offered (not yet captured): B4/B5/B6 JIS, A6, Executive, 5½×8½", Com10/Monarch/DL/C6/C5 Env., 8×13", 8½×13", 8¼×13", 8K, 16K, A3, 11×17", Custom.

- **Input Tray (`GDIP +0x09` — matches `ricoh_gdi_tray` in `gdi/ricoh_gdi.h`):**
  - `0x00` = Auto Tray Select (`auto`)
  - `0x01` = Bypass Tray (`manual`, 1 sheet, 60–160 g/m², duplex/auto-select disabled by hardware)
  - `0x02` = Tray 1 (`main`, 250 sheets, 60–160 g/m²; duplex limited to 60–90 g/m²)

- **Media Type (`GDIP +0x0a` — note divergence from SP 210SU `ricoh_gdi_media`!):**
  | Code | SP C240SF Driver UI Label | PWG 5101.1 / IPP `media-type` | SP 210SU `ricoh_gdi.h` |
  | :---: | :--- | :--- | :--- |
  | `0x00` | Plain/Middle Thick/Recycled (default) | `auto` / `stationery` | `PLAIN_RECYCLED` |
  | `0x01` | Middle Thick (75 to 90 g/m²) | `stationery` | **`PLAIN` (differs!)** |
  | `0x02` | Recycled | `stationery-recycled` | `RECYCLED` |
  | `0x03` | Color | `stationery-colored` | — |
  | `0x04` | Letterhead | `stationery-letterhead` | — |
  | `0x05` | Preprinted | `stationery-preprinted` | — |
  | `0x06` | Prepunched | `stationery-prepunched` | — |
  | `0x07` | Labels | `labels` | — |
  | `0x08` | Bond | `stationery-bond` | — |
  | `0x09` | Cardstock | `cardstock` | — |
  | `0x0c` (`12`) | Thick 2 (106 to 160 g/m²) | `stationery-heavyweight` | `THICK` |
  | `0x0e` (`14`) | Envelope | `envelope` | — |
  | `0x0f` (`15`) | Plain (66 to 74 g/m²) | `stationery` | — |
  | `0x10` (`16`) | Thick 1 (91 to 105 g/m²) | `stationery-heavyweight` | — |
  | `0x12` (`18`) | Thin (60 to 65 g/m²) | `stationery-lightweight` | **`THIN=0x0d` (differs!)** |

### Additional Framing & ITU-T T.82 (JBIG1) Notes
- **Last-band `bh = YD + 2` invariant:** Observed across every paper size and `booklet` (`A4`: 160/158, `A5`: 154/152, `Legal`: 10/8, `Letter`: **258/256**, `booklet`: 81/79). When `height % 256 == 2` (Letter `6402`), the Windows driver merges the 2-line remainder into the final band (`bh=258`, `YD=256`) instead of emitting a `YD=0` band — `ricoh_gdi_make_band()` must relax its `<= 256` check before implementing an SP C240SF emitter.
- **JBIG1 BIH flags:** `ORDER = 0x03` (`JBG_ILEAVE | JBG_SMID`), `OPTIONS = 0x40` (`JBG_LRLTWO`, 2-line lowest-resolution template — matches SP 210SU `RICOH_JBIG_OPTIONS = 0x40` in `gdi/ricoh_jbig.h`, whereas DDST `rastertoricohddst` uses `0x48 = JBG_LRLTWO | JBG_TPBON`).
- `Booklet` emits 2 `GDIP` pages (**Page 2 first**, `GDIP +0x21=0x0d` or blank `0x2d`; then **Page 1** with `0x05`), each carrying 28 `GDIB` bands (last band height `81`, total `6993` lines) while `GDIP +0x36..+0x37=0x001a` (`26`).
- Real 4-plane `K, C, M, Y` encoding is now **100% verified byte-for-byte** across `speed`, `standard`, `fine`, `economy on/off`, `icm`, and `only-*` captures (`exact=True`, `JIDG` trailer reached on all 27 bands).
