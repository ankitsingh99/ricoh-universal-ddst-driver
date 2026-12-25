# Ricoh Universal DDST/GDI/LHPL CUPS Driver Suite

[![CI](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/actions/workflows/ci.yml/badge.svg)](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/ankitsingh99/ricoh-universal-ddst-driver?color=blue)](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/releases)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Vibe score](https://isvibecoded.com/api/badge?repo=ankitsingh99/ricoh-universal-ddst-driver)](https://isvibecoded.com/ankitsingh99/ricoh-universal-ddst-driver)

Native CUPS raster filters and PPD profiles for Ricoh DDST, Binary GDI, and LHPL laser printers (plus RtScan USB flatbed scanning on supported MFP models) on Linux, FreeBSD, OpenBSD, NetBSD, macOS (Apple Silicon and Intel), and Solaris/illumos.

These entry-level Ricoh and compatible Lenovo engines do not ship official Linux, BSD, or modern Apple Silicon drivers and are missing from standard queues (`foo2zjs`, OpenPrinting, Gutenprint, HPLIP). This repository implements the wire protocols in C (`rastertoricohddst`, `rastertoricohgdi`, `rastertoricohlhpl`, and `ricoh-scan`) directly from packet captures.

## Hardware Testing & Model Support Status

Only a subset of models has been tested on physical hardware. See [`SUPPORTED_MODELS.md`](SUPPORTED_MODELS.md) and [`registry/devices.json`](registry/devices.json) for the evidence-level matrix (`E0`–`E4`).

Hardware-tested print models:
- Ricoh SP 150 / SP 150SU (LHPL over USB), reported by Maxim ([@maxrys](https://github.com/maxrys)) in [#1](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/1).
- Ricoh SP 200 (DDST over USB), tested on macOS Apple Silicon and Linux.
- Ricoh SP 203SFNw (DDST over USB), tested on macOS by [@o-sokhan](https://github.com/o-sokhan).
- Lenovo LJ2268 (LHPL over USB), tested on macOS ARM64 by Hongbin Yu ([@glamic](https://github.com/glamic)) and on Ubuntu 26.04 x86_64 (CUPS 2.4.16, A4 and A5) by Keith Leong ([@keithubyte](https://github.com/keithubyte)).

Extrapolated / pending physical testing:
- SP 100, SP 110/111/112, SP 210/210SU, SP 230, SP 310, SP C240SF (protocol dissected in [#10](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/10), see [`docs/protocols/BINARY_GDI.md`](docs/protocols/BINARY_GDI.md)), and remaining Lenovo/OEM clones are based on protocol analysis and mock/fixture tests rather than confirmed prints from this driver.
- `ricoh-scan` (`05ca:044f` SP 210SU–213SU, `05ca:042c` SP 100SU, `05ca:0448` SP 111SU–112SU) passes protocol and mock tests (`make test-scanner`), but no saved scan from physical hardware has been reported yet.

Use release **`v0.3.0`** or newer for LHPL models, Binary GDI (`rastertoricohgdi`), and `ricoh-scan`. Report test results or unsupported printers through [GitHub Discussions](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/discussions) or `./detect_printer.sh --report`.

## Supported Models

| Family | Models | Protocol | Filter | PPD | Max DPI | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| Ricoh SP 100 | SP 100, 100e, 100SU, 100SF | DDST v1 | `rastertoricohddst` | [`ppd/ricoh-sp100.ppd`](ppd/ricoh-sp100.ppd) | 600 | Manual feed |
| Ricoh SP 110 | SP 110, 111, 112 (incl. SU/SF) | DDST v1 | `rastertoricohddst` | [`ppd/ricoh-sp111.ppd`](ppd/ricoh-sp111.ppd) | 1200x600 | Manual feed |
| Ricoh SP 150 | SP 150, 150w, 150SU, 150SUw | LHPL | `rastertoricohlhpl` | [`ppd/ricoh-sp150.ppd`](ppd/ricoh-sp150.ppd) | 600 | 64-byte framing, T.85 JBIG |
| Ricoh SP 200 | SP 200, 201N/NW, 202, 203, 204S/SF | DDST v1 | `rastertoricohddst` | [`ppd/ricoh-sp200.ppd`](ppd/ricoh-sp200.ppd) | 1200x600 | Verified on SP 200 / SP 203SFNw |
| Ricoh SP 210 | SP 210, 211, 212, 213, 220 | DDST v1 | `rastertoricohddst` | [`ppd/ricoh-sp210.ppd`](ppd/ricoh-sp210.ppd) | 1200x600 | Manual feed |
| Ricoh SP 210SU | SP 210SU, 212SU, 212SF | Binary GDI | `rastertoricohgdi`, `ricoh-scan` | [`ppd/ricoh-sp210su.ppd`](ppd/ricoh-sp210su.ppd) | 600 | Flatbed scanner via `ricoh-scan` |
| Ricoh SP 230 | SP 230DNw, 230SFNw | DDST v1 | `rastertoricohddst` | [`ppd/ricoh-sp230.ppd`](ppd/ricoh-sp230.ppd) | 1200x600 | Auto duplex (unverified) |
| Ricoh SP 310 | SP 310DN, 311DN/SFN, 325, 3710 | DDST v1 | `rastertoricohddst` | [`ppd/ricoh-sp310.ppd`](ppd/ricoh-sp310.ppd) | 1200x600 | Auto duplex, multi-tray (unverified) |
| Lenovo OEM | LJ2268, LJ2208, M7208, M7268, M100D, L100D | LHPL | `rastertoricohlhpl` | [`ppd/ricoh-sp150.ppd`](ppd/ricoh-sp150.ppd) | 600 | LJ2268 verified on macOS & Ubuntu |
| Other OEMs | Gestetner, Lanier, Savin, Nashuatec, Rex-Rotary, NRG, Infotec | DDST / LHPL | Matching filter | Matching PPD | Match base | Candidate clones |

## Protocols

Each filter reads standard `application/vnd.cups-raster` from CUPS and emits the device wire stream directly:

- `rastertoricohddst` (SP 100/111/200/210/230/310): wraps ITU-T T.82 JBIG1 stripes (`options=0x48`, `order=0x03`) inside PJL headers with `@PJL SET IMAGELEN` and per-page `@PJL SET DOTCOUNT` computed with 64-bit `popcount` (portable C fallback on non-GCC/Clang). Pads macOS `cgpdftoraster` `ImagingBoundingBox` rasters to full-page dimensions (`pad_to_page`) to prevent top/left clipping, handles A4, Letter, Legal, A5, A6, JIS B5, and Executive, and aborts cleanly on JBIG allocation failures.
- `rastertoricohgdi` (SP 210SU series): writes big-endian binary framing (`GDIJ`, `GJET`, `GDIP`, `GDIB` 256-line bands, `JIDG` trailer) with 32-byte-aligned JBIG1 payloads. Details are in [`docs/protocols/BINARY_GDI.md`](docs/protocols/BINARY_GDI.md).
- `rastertoricohlhpl` (SP 150 / Lenovo LJ2268): emits 64-byte XOR-checksummed frames (`@sj`, `@sp`, `@ep`) with ITU-T T.85 single-progression JBIG (`L0=128`, SDRST resets) and 128 blank top-padding scanlines.
- `ricoh-scan` / `libricohscanner.a` (RtScan USB MFP scanner): communicates over bulk endpoints `0x02` OUT / `0x82` IN (`05ca:044f`, `05ca:042c`, `05ca:0448`) at 300 and 600 DPI in 8-bit PGM grayscale or 24-bit RGB PPM, with atomic file output. Available via CLI (`ricoh-scan scan -o scan.ppm --res 300 --mode color`) and the loopback-only web UI (`/scan`). An eSCL/AirScan bridge is planned in [`docs/ROADMAP.md`](docs/ROADMAP.md).

See [`SYSTEM_DESIGN.md`](SYSTEM_DESIGN.md) for sequence diagrams and lower-level details.

## Supported Operating Systems

- Linux: Debian, Ubuntu, Linux Mint, Pop!_OS, Raspberry Pi OS (ARM32/ARM64), Fedora, RHEL, CentOS, AlmaLinux, Rocky Linux, openSUSE/SLES, Arch Linux, Manjaro, Alpine (musl), Void, Gentoo.
- BSD: FreeBSD, OpenBSD, NetBSD, DragonFly BSD.
- macOS: Big Sur through Tahoe (Apple Silicon and Intel x86_64).
- Unix: Solaris/illumos (OpenIndiana, OmniOS, SmartOS), AIX.

## Installation

### Pre-built releases

Download packages from [GitHub Releases](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/releases).

macOS (`.pkg`):

```bash
sudo installer -pkg ricoh-universal-ddst-driver-<version>-macOS.pkg -target /
```

Debian / Ubuntu (`.deb`):

```bash
sudo dpkg -i ricoh-universal-ddst-driver_<version>_amd64.deb
sudo apt-get install -f
```

Portable tarball (`.tar.gz`):

```bash
tar -xzf ricoh-universal-ddst-driver-<version>-<os>-<arch>.tar.gz
cd ricoh-universal-ddst-driver-<version>-<os>-<arch>
./setup.sh
```

### Dependencies (source build)

macOS (Homebrew):

```bash
brew install cups jbigkit ghostscript libusb
```

Debian / Ubuntu / Mint / Raspberry Pi OS:

```bash
sudo apt update
sudo apt install -y libcups2-dev libcupsimage2-dev libjbig-dev jbigkit-bin gcc ghostscript cups cups-client libusb-1.0-0-dev
```

Fedora / RHEL / AlmaLinux:

```bash
sudo dnf install -y cups-devel cups-libs jbigkit-devel jbigkit-libs gcc ghostscript libusb1-devel
```

Arch / Manjaro:

```bash
sudo pacman -S --needed cups ghostscript jbigkit gcc libusb
```

### Automated source setup

Connect and power on the printer over USB, then run:

```bash
git clone https://github.com/ankitsingh99/ricoh-universal-ddst-driver.git
cd ricoh-universal-ddst-driver
./setup.sh
```

`setup.sh` detects the OS, installs missing dependencies, builds the filters, installs all PPDs, probes the USB printer, and registers a CUPS queue.

### Manual source setup

Install binaries and PPDs:

```bash
sudo make install
```

Find the device URI:

```bash
# macOS
/usr/libexec/cups/backend/usb | grep -i ricoh

# Linux
lpinfo -v | grep -i ricoh
```

For raw TCP 9100 network printers, use `socket://<printer-ip>:9100`.

Installed PPD paths:

| Model | macOS | Linux | FreeBSD / OpenBSD / NetBSD |
| --- | --- | --- | --- |
| SP 100 / 100SU / 100SF | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp100.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp100.ppd` | `/usr/local/share/cups/model/ricoh-sp100.ppd` |
| SP 110 / 111 / 112 | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp111.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp111.ppd` | `/usr/local/share/cups/model/ricoh-sp111.ppd` |
| SP 150 / 150w / 150SU | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp150.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp150.ppd` | `/usr/local/share/cups/model/ricoh-sp150.ppd` |
| SP 200 / 201 / 204 | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp200.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp200.ppd` | `/usr/local/share/cups/model/ricoh-sp200.ppd` |
| SP 210 / 212 / 213 / 220 | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp210.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp210.ppd` | `/usr/local/share/cups/model/ricoh-sp210.ppd` |
| SP 210SU / 212SU | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp210su.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp210su.ppd` | `/usr/local/share/cups/model/ricoh-sp210su.ppd` |
| SP 230DNw / 230SFNw | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp230.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp230.ppd` | `/usr/local/share/cups/model/ricoh-sp230.ppd` |
| SP 310 / 311 / 325 / 3710 | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp310.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp310.ppd` | `/usr/local/share/cups/model/ricoh-sp310.ppd` |

Register the queue (or add it through `http://localhost:631`) and print a test page:

```bash
QUEUE_NAME="Ricoh_SP_210_DDST"
DEVICE_URI="usb://RICOH/SP%20210%20DDST"
PPD_PATH="/Library/Printers/PPDs/Contents/Resources/ricoh-sp210.ppd"

sudo lpadmin -p "$QUEUE_NAME" -v "$DEVICE_URI" -P "$PPD_PATH" -E
sudo cupsenable "$QUEUE_NAME"
sudo cupsaccept "$QUEUE_NAME"
echo "Test print from Ricoh Driver" | lpr -P "$QUEUE_NAME"
```

## Printer Detection

`detect_printer.sh` scans USB buses (CUPS backends, macOS IOKit, Linux sysfs) and IEEE 1284 Device IDs to match printers to their protocol:

```bash
./detect_printer.sh          # or: make detect
./detect_printer.sh --json   # machine-readable output
./detect_printer.sh --report # draft a GitHub issue for an unsupported device
./detect_printer.sh --submit # submit directly if gh is authenticated
```

## Network & Mobile Printing (AirPrint / IPP)

`enable_network_printing.sh` shares a USB queue over IPP and mDNS with `retry-current-job` offline spooling so phones and laptops stay able to submit jobs while the printer is powered off or unplugged; queued jobs flush when USB reconnects.

```bash
./enable_network_printing.sh           # or: make enable-sharing
./enable_network_printing.sh --status  # or: make status-sharing
./enable_network_printing.sh --disable # or: make disable-sharing
```

From iOS (AirPrint), select the shared queue in the system print sheet. Android discovers it via the Default Print Service or Mopria. Desktop clients can add `ipp://<host-ip>:631/printers/Ricoh_SP_200_DDST`.

## Troubleshooting

- `insecure permissions (0100755/uid=501)` on macOS: CUPS refuses filters owned by a non-root user. Run `sudo make install`, or fix ownership manually with `sudo chown -R root:wheel /Library/Printers/Ricoh && sudo chmod 755 /Library/Printers/Ricoh/Filter/rastertoricohddst`.
- Printer offline on Apple Silicon: approve the "Allow accessory to connect?" prompt (or check System Settings -> Privacy & Security -> Allow accessories to connect), then verify USB visibility via `/usr/libexec/cups/backend/usb` (macOS) or `lsusb` / `lpinfo -v` (Linux).
- Clear stuck jobs with `cancel -a`.
- `usb ... error -71` mid-job on Linux: some LHPL/DDST devices (for example Lenovo LJ2268 `17ef:5439`) stall behind unpowered or intermediate USB hubs. Plug directly into a host USB port.
- Official Ricoh SP 150 macOS Intel driver fails silently on macOS 14+: CUPS sandboxing rejects `.app` filter paths. Prefer `rastertoricohlhpl` with `ppd/ricoh-sp150.ppd`. If you still need the legacy Intel driver, copy each `.app` filter without the extension and strip `.app` from `/etc/cups/ppd/RICOH_SP_150*.ppd` (reported by [@maxrys](https://github.com/maxrys) in [#1](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/1)):

```bash
for variant in "" "w" "SU" "SUw"; do
    if [ -f "/usr/libexec/cups/filter/RICOH_SP_150${variant}Filter.app" ]; then
        sudo cp "/usr/libexec/cups/filter/RICOH_SP_150${variant}Filter.app" \
                "/usr/libexec/cups/filter/RICOH_SP_150${variant}Filter"
        sudo chmod 755 "/usr/libexec/cups/filter/RICOH_SP_150${variant}Filter"
    fi
done

for f in /etc/cups/ppd/RICOH_SP_150*.ppd; do
    [ -f "$f" ] || continue
    sudo sed -i '.bak' \
        -e 's/RICOH_SP_150Filter\.app/RICOH_SP_150Filter/g' \
        -e 's/RICOH_SP_150wFilter\.app/RICOH_SP_150wFilter/g' \
        -e 's/RICOH_SP_150SUFilter\.app/RICOH_SP_150SUFilter/g' \
        -e 's/RICOH_SP_150SUwFilter\.app/RICOH_SP_150SUwFilter/g' \
        "$f"
done

sudo launchctl kickstart -k system/org.cups.cupsd
```

## Repository Layout

| Path | Purpose |
| --- | --- |
| `rastertoricohddst.c`, `rastertoricohjbig.c` | DDST and legacy SP 200 CUPS raster filters |
| `rastertoricohgdi.c`, `gdi/` | Binary GDI filter, packet framing, and striped JBIG encoder |
| `rastertoricohlhpl.c`, `jbig/` | LHPL filter and vendored JBIG T.85 encoder sources |
| `scanner/` | RtScan USB flatbed scanner library (`libricohscanner.a`) and `ricoh-scan` CLI |
| `src/libricohwire/` | Shared error codes, checked math, sanitization, and device quirks |
| `ppd/` | PPD profiles for SP 100, 110, 150, 200, 210, 210SU, 230, and 310 series |
| `registry/devices.json`, `SUPPORTED_MODELS.md` | Machine-readable device registry and evidence matrix |
| `tools/ricoh_probe.c`, `tools/driverctl.py` | Quirks lookup, protocol dry-run, and redacted diagnostic toolkit |
| `web_interface.py` | Local print queue monitor and scanner UI (`/scan`, loopback by default) |
| `detect_printer.sh`, `enable_network_printing.sh` | USB/IEEE 1284 detection and IPP/AirPrint sharing scripts |
| `setup.sh`, `test_print.sh`, `uninstall.sh` | Install, diagnostic print, and uninstall helpers |
| `packaging/`, `Makefile` | Multi-OS build and `.deb` / `.pkg` / `.tar.gz` packaging |
| `test_prints/`, `tests/` | Golden `.prn` fixtures, unit/coverage/sanitizer/OS test suites |
| `docs/protocols/`, `docs/ROADMAP.md`, `docs/REPOSITORY_AUDIT.md` | Wire specs, roadmap, and codebase audit |
| `SYSTEM_DESIGN.md`, `AUTHORS.md`, `CONTRIBUTING.md`, `SECURITY.md` | Architecture notes, credits, contribution guide, and security policy |
| `.github/workflows/ci.yml`, `.github/workflows/release.yml` | CI and release packaging workflows |

## Testing & Packaging

```bash
make test-coverage    # unit + integration tests (>= 95% line coverage gate)
make test-sanitizers  # ASan + UBSan + fuzz smoke harness
make test-gdi         # Binary GDI framing and JBIG tests
make test-scanner     # RtScan protocol and mock runtime tests
make test-registry    # registry/devices.json schema checks
make test-golden      # golden .prn stream validation
make test-web         # web UI security headers, CSRF, and /api/v1/* tests
make test-os          # C99 portability, GNU make / bmake, PPD & path checks
make test-network     # AirPrint / IPP sharing tests
make test-prints      # regenerate wire captures and logs
make test             # print a diagnostic page to the configured queue
```

Build release packages into `dist/`:

```bash
make package      # native OS package + tarballs
make package-deb  # Debian / Ubuntu .deb
make package-pkg  # macOS .pkg
make package-tar  # portable .tar.gz archives
```

Pushing a version tag (for example `git tag v0.3.0 && git push origin v0.3.0`) runs `.github/workflows/release.yml` to build, checksum, and attach artifacts to GitHub Releases.

## Credits

- [Alexey (@madlynx)](https://github.com/madlynx) — original `ricoh-sp100` DDST protocol analysis and PJL framing.
- [Markus Kuhn](https://www.cl.cam.ac.uk/~mgk25/jbigkit/) — `jbigkit` (`libjbig`), used for ITU-T T.82 JBIG1 encoding.
- [Oleh Sokhan (@o-sokhan)](https://github.com/o-sokhan) — macOS `cgpdftoraster` margin padding (`pad_to_page`, verified on SP 203SFNw), JBIG OOM abort handling, legacy PPD naming fix, and A5/A6/JIS B5/Executive sizes.
- [Hongbin Yu (@glamic)](https://github.com/glamic) — Lenovo LJ2268 LHPL verification on macOS ARM64.
- [Keith Leong (@keithubyte)](https://github.com/keithubyte) — Lenovo LJ2268 verification on Ubuntu 26.04 x86_64 and A5 sizing/centering patch ([#9](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/9)).
- [Maxim (@maxrys)](https://github.com/maxrys) — Ricoh SP 150SU print report and macOS `.app` filter workaround.
- The CUPS and OpenPrinting maintainers.

## Contributing & License

Hardware reports, packet captures, bug fixes, and pull requests are welcome; see [`CONTRIBUTING.md`](CONTRIBUTING.md). Parts of this repository's protocol research, code refactoring, and documentation were drafted with AI assistance and reviewed against captures and tests. Licensed under the [MIT License](LICENSE).
