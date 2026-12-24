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
| Duplex Off / On | `GDIJ +0x10` | `0x00` / `0x02` | All 4 duplex modes emit **back-side first** (`2, 1, 4, 3`) |
| Duplex page flags | `GDIP +0x21` | `0x01` / `0x05` / `0x0d` / `0x2d` | Simplex=`0x01`, front=`0x05`, back=`0x0d`, blank back=`0x2d` (`|0x20`) |
| Color / mono job flag | `GDIJ +0x18` | `0x00` / `0x01` | `0x00` = 1-plane mono, `0x01` = 4-plane **`K, C, M, Y`** color |
| CMYK separation mask | `GJET +0x94..+0x97` | `01 01 01 01` | 4-byte enable mask in **`K, C, M, Y`** order (`+0x94=K`, `+0x95=C`, `+0x96=M`, `+0x97=Y`) |
| 4-plane band payload lengths | `GDIB +0x08..+0x17` | 4 × `uint32_t` BE | **`K_len, C_len, M_len, Y_len`**; payloads follow the 32B `GDIB` header back-to-back |
| `Utilizza ICM` / `Use ICM` | — | — | Byte count drops in `std_icm_on` (`170,980 B` vs `463,516 B`) due to host-side color profile screening |

Additional framing notes:
- Last band of standard 27-band A4 pages has BIH `YD=158` vs. `GDIB` band height `160`.
- `Booklet` emits 2 `GDIP` pages (**Page 2 first**, `GDIP +0x21=0x0d` or blank `0x2d`; then **Page 1** with `0x05`), each carrying 28 `GDIB` bands (last band height `81`, total `6993` lines) while `GDIP +0x36..+0x37=0x001a` (`26`).
- Real 4-plane `K, C, M, Y` encoding is now **100% verified byte-for-byte** across `speed`, `standard`, `fine`, `economy on/off`, `icm`, and `only-*` captures (`exact=True`, `JIDG` trailer reached on all 27 bands).
