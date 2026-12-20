# Ricoh Universal DDST/GDI/LHPL CUPS Driver Suite (Linux, BSD, macOS & Unix)

[![CI](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/actions/workflows/ci.yml/badge.svg)](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/ankitsingh99/ricoh-universal-ddst-driver?color=blue)](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/releases)
[![Discussions](https://img.shields.io/badge/Discussions-Community%20Q%26A-orange.svg)](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/discussions)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20FreeBSD%20%7C%20OpenBSD%20%7C%20NetBSD%20%7C%20macOS%20%7C%20Solaris-blue.svg)](#supported-operating-systems)
[![CUPS Version](https://img.shields.io/badge/CUPS-2.0%2B-blue.svg)](#prerequisites--dependencies)

A native, high-performance CUPS raster filter and Adobe-compliant PPD driver suite for **Ricoh DDST, GDI, and LHPL monochrome laser and multifunction printers** on **Linux**, **FreeBSD**, **OpenBSD**, **NetBSD**, **macOS** (Apple Silicon M1/M2/M3/M4 & Intel x86_64), and **Solaris/illumos**.

Consumer and SMB Ricoh laser printers lack official Linux and BSD/macOS drivers and are absent from standard printer stacks (`foo2zjs`, OpenPrinting, Gutenprint, HPLIP). This project provides direct native C implementations of both the **Ricoh DDST wire protocol** (PJL + ITU-T T.82 JBIG1) and the **Ricoh LHPL wire protocol** (PJL + 64-byte framing + ITU-T T.85 JBIG-KIT) reverse-engineered from USB traffic.

---

> [!IMPORTANT]
> **Hardware Testing & Model Support Status**
> - **Tested Hardware (Printing)**:
>   - **Ricoh SP 150 / SP 150SU**: LHPL USB printing verified (reported by **Maxim ([@maxrys](https://github.com/maxrys))** in [#1](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/1)).
>   - **Ricoh SP 200**: USB printing verified on macOS (Apple Silicon) and Linux.
>   - **Ricoh SP 203SFNw**: USB printing verified on macOS by **[@o-sokhan](https://github.com/o-sokhan)**.
>   - **Lenovo LJ2268**: LHPL USB printing verified on **macOS Apple Silicon (ARM64)** by **Hongbin Yu ([@glamic](https://github.com/glamic))** and on **Linux (Ubuntu 26.04 x86_64, CUPS 2.4.16, A4 & A5)** by **Keith Leong ([@keithubyte](https://github.com/keithubyte))**.
> - **Extrapolated Models (Printing & Scanning)**:
>   - Other print models (SP 100, SP 110/111/112, SP 210/210SU, SP 230, SP 310 series, and remaining Lenovo/OEM clones) are **extrapolated** from DDST, Binary GDI, and LHPL protocol specifications and reverse-engineered packet captures, and have **not yet been physically tested** by the maintainer.
>   - **Scanner (`ricoh-scan`)**: The RtScan USB scanner tool (`05ca:044f` SP 210SU/211SU/212SU/213SU, `05ca:042c` Aficio SP 100SU, `05ca:0448` Aficio SP 111SU/112SU) is verified against protocol/mock test suites (`make test-scanner`), but **no physical hardware scan has been saved and reported yet** on macOS or Linux.
> - **Recommended Release**: Use **`v0.3.0`** (or newer) for LHPL models (SP 150 / Lenovo LJ2268), Binary GDI (`rastertoricohgdi`), and `ricoh-scan` scanning support.
> - **Community Testing & Discussions**: If you use this driver with other Ricoh models (printing or scanning) and encounter any issues or have a successful test to report, please [**Open a Discussion on GitHub**](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/discussions) or submit an issue (`./detect_printer.sh --report`).
> - **Contributions & Roadmap**: Community contributions (hardware verification reports, USB packet captures, and pull requests) are warmly welcomed! This project will continue to grow with community assistance and testing as more printers using the same or similar protocols are discovered, and as new features are requested, the maintainer and community will actively explore and work on implementing them.

> [!NOTE]
> **AI Usage Notice**: This project utilized Artificial Intelligence (AI) assistance for protocol analysis, codebase modernization, and multi-model feature extrapolation.

---

## Supported Printers & Hardware Matrix

| Series Family | Supported Models | Protocol | Native Filter | PPD Profile | Max Resolution | Features |
|---|---|---|---|---|---|---|
| **Ricoh SP 100 Series** | SP 100, SP 100e, SP 100SU, SP 100SF | **DDST v1** | `rastertoricohddst` | [`ppd/ricoh-sp100.ppd`](ppd/ricoh-sp100.ppd) | 600 DPI | Manual Feed |
| **Ricoh SP 110 Series** | SP 110, SP 111, SP 112 (incl. SU/SF) | **DDST v1** | `rastertoricohddst` | [`ppd/ricoh-sp111.ppd`](ppd/ricoh-sp111.ppd) | 1200x600 DPI | Manual Feed, Fanless |
| **Ricoh SP 150 Series** | SP 150, SP 150w, SP 150SU, SP 150SUw | **LHPL** | `rastertoricohlhpl` | [`ppd/ricoh-sp150.ppd`](ppd/ricoh-sp150.ppd) | 600 DPI | 64-byte framing, T.85 JBIG |
| **Ricoh SP 200 Series** | SP 200, SP 201N/NW, SP 202, SP 203, SP 204S/SF | **DDST v1** | `rastertoricohddst` | [`ppd/ricoh-sp200.ppd`](ppd/ricoh-sp200.ppd) | 1200x600 DPI | Manual Feed, 22 ppm |
| **Ricoh SP 210 Series** | SP 210, SP 211, SP 212, SP 213, SP 220 | **DDST v1** | `rastertoricohddst` | [`ppd/ricoh-sp210.ppd`](ppd/ricoh-sp210.ppd) | 1200x600 DPI | Manual Feed, Fast-warmup |
| **Ricoh SP 210SU MFP** | SP 210SU, SP 212SU, SP 212SF | **Binary GDI / DDST** | `rastertoricohgdi` & `ricoh-scan` | [`ppd/ricoh-sp210su.ppd`](ppd/ricoh-sp210su.ppd) | 600 DPI | Binary GDI Framing + Flatbed Scanner |
| **Ricoh SP 230 Series** | SP 230DNw, SP 230SFNw | **DDST v1** | `rastertoricohddst` | [`ppd/ricoh-sp230.ppd`](ppd/ricoh-sp230.ppd) | 1200x600 DPI | Hardware Auto Duplex |
| **Ricoh SP 310 / 325 / 3710** | SP 310DN, SP 311DN/SFN, SP 325, SP 3710 | **DDST v1** | `rastertoricohddst` | [`ppd/ricoh-sp310.ppd`](ppd/ricoh-sp310.ppd) | 1200x600 DPI | Auto Duplex + Multi-Tray |
| **Lenovo OEM Clones** | Lenovo LJ2268, LJ2208, M7208, M7268, M100D, L100D | **LHPL** | `rastertoricohlhpl` | [`ppd/ricoh-sp150.ppd`](ppd/ricoh-sp150.ppd) | 600 DPI | Compatible LHPL engine (LJ2268 verified on macOS ARM64 & Ubuntu Linux; A4 & A5) |
| **Generic OEM Clones** | Equivalent Gestetner, Lanier, Savin, Nashuatec, Rex-Rotary, NRG, Infotec models | DDST / LHPL | Matching Filter | Matching PPD | Match Base | Auto-detected via IEEE 1284 Device ID |

---

## Tri-Protocol Printing & Multifunction Scanner Architecture

The suite accepts standard CUPS raster (`application/vnd.cups-raster`) and routes it through the appropriate native protocol filter based on the target printer engine:

1. **Ricoh DDST Protocol (`rastertoricohddst`)**:
   - Used by Ricoh SP 100, SP 111, SP 200, SP 210, SP 230, and SP 310 series.
   - Encapsulates bi-level bitmap data in ITU-T T.82 JBIG1 format.
   - Uses HP-PJL directives with `@PJL SET IMAGELEN` and calculates per-page hardware dot counts via `@PJL SET DOTCOUNT` to trigger page ejection.

2. **Ricoh Binary GDI Protocol (`rastertoricohgdi`)**:
   - Used by Ricoh SP 210 / SP 210SU series requiring raw binary packet streams.
   - Employs binary packet framing (`GDIJ` job header, `GJET` environment setup, `GDIP` page record, `GDIB` 256-line band slices, `JIDG` trailer).
   - Encodes each band slice with 32-byte payload-aligned ITU-T T.82 JBIG1 compression.

3. **Ricoh LHPL Protocol (`rastertoricohlhpl`)**:
   - Used by Ricoh SP 150 series and compatible Lenovo OEM engines.
   - Employs 64-byte binary packet frames with XOR checksums (`@sj` Start Job, `@sp` Start Page, `@ep` End Page).
   - Encodes data via standard ITU-T T.85 single-progression JBIG compression with $L_0=128$ stripe height, SDRST resets, and 128 blank top-padding scanlines to prevent engine stall.

4. **Multifunction Scanner Subsystem (`ricoh-scan` & `libricohscanner.a`)**:
   - Reverse-engineered proprietary Ricoh "RtScan" USB scanner protocol over bulk endpoints (`0x02` OUT / `0x82` IN, Vendor `05ca`, Product IDs `0x044f` SP 210SU–213SU, `0x042c` SP 100SU, `0x0448` SP 111SU–112SU).
   - Supports optical flatbed scanning at **300 & 600 DPI** in **Grayscale (8-bit PGM)** and **Color (24-bit RGB PPM)**.
   - Built-in sensor calibration, reversible scanline decoding, and atomic file commit (`ricoh-scan scan -o scan.ppm --res 300 --mode color`).
   - Accessible via command line (`ricoh-scan`) and the local Web Portal (`/scan`, loopback-only by default). *(An eSCL/AirScan network scanner bridge is planned — not yet implemented; see [`docs/ROADMAP.md`](docs/ROADMAP.md).)*

---

## Auto Printer Model Detection

The driver suite includes an automated hardware discovery and protocol classification engine that scans USB buses (via CUPS backends, macOS IOKit, and Linux sysfs) and IEEE 1284 Device IDs to identify connected Ricoh laser printer models and automatically map their optimal protocol (**DDST** vs **LHPL**):

```bash
# Run auto-detection
./detect_printer.sh
# Or via make:
make detect

# Machine-readable JSON output (for scripting/integrations):
./detect_printer.sh --json

# Generate a pre-filled GitHub issue with USB Device IDs and CUPS logs for an unsupported printer:
./detect_printer.sh --report
# Or submit directly if GitHub CLI ('gh') is authenticated:
./detect_printer.sh --submit
```

---

## Supported Operating Systems

- **Linux**: Debian, Ubuntu, Linux Mint, Pop!_OS, Raspberry Pi OS (ARM32/ARM64), Fedora, RHEL, CentOS, AlmaLinux, Rocky Linux, openSUSE / SLES, Arch Linux, Manjaro, Alpine Linux (musl libc), Void Linux, Gentoo
- **BSD**: FreeBSD, OpenBSD, NetBSD, DragonFly BSD
- **macOS**: macOS Tahoe, Sequoia, Sonoma, Ventura, Monterey, Big Sur (Apple Silicon & Intel x86_64)
- **Unix**: Solaris / illumos (OpenIndiana, OmniOS, SmartOS), AIX, and standard POSIX CUPS environments

---

## Pre-Built Packages & Installation Methods

Pre-compiled binary packages and standalone installers are available for every release on the [**GitHub Releases Page**](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/releases).

### Option A: macOS Installer Package (`.pkg`)
Download the `.pkg` installer from [Releases](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/releases) and double-click to install, or install via Terminal:
```bash
sudo installer -pkg ricoh-universal-ddst-driver-<version>-macOS.pkg -target /
```

### Option B: Debian / Ubuntu Package (`.deb`)
Download the `.deb` package for your architecture and install:
```bash
sudo dpkg -i ricoh-universal-ddst-driver_<version>_amd64.deb
sudo apt-get install -f
```

### Option C: Standalone Release Tarball (`.tar.gz`)
Download the pre-compiled binary tarball for your platform, extract, and run the automated setup:
```bash
tar -xzf ricoh-universal-ddst-driver-<version>-<os>-<arch>.tar.gz
cd ricoh-universal-ddst-driver-<version>-<os>-<arch>
./setup.sh
```

---

## Step-by-Step Source Build & Configuration Guide

### Method 1: Automated Source Setup

1. Connect your Ricoh printer via USB and power it ON.
2. Clone the repository and execute `./setup.sh`:
   ```bash
   git clone https://github.com/ankitsingh99/ricoh-universal-ddst-driver.git
   cd ricoh-universal-ddst-driver
   chmod +x setup.sh test_print.sh uninstall.sh
   ./setup.sh
   ```
3. The script will automatically detect your OS, install dependencies, compile the filter, install all PPD profiles, detect your connected Ricoh model, and register the print queue.

---

### Method 2: Manual Setup for a Specific Model

#### Step 1: Install Driver Binaries & PPD Library
```bash
sudo make install
```

#### Step 2: Discover Your Printer's Device URI
- **USB Discovery (macOS)**:
  ```bash
  /usr/libexec/cups/backend/usb | grep -i ricoh
  ```
- **USB Discovery (Linux)**:
  ```bash
  lpinfo -v | grep -i ricoh
  ```
  *(Example output: `direct usb://RICOH/SP%20210%20DDST?serial=ABC123`)*

- **Network / Wi-Fi Printers**:
  Use standard raw Port 9100 socket:
  ```text
  socket://<printer-ip-address>:9100
  ```

#### Step 3: Select the PPD Profile for Your Model

| Printer Model | macOS Installed PPD Path | Linux Installed PPD Path | FreeBSD / OpenBSD / NetBSD Path |
|---|---|---|---|
| **SP 100 / SP 100SU / SP 100SF** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp100.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp100.ppd` | `/usr/local/share/cups/model/ricoh-sp100.ppd` |
| **SP 110 / SP 111 / SP 112** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp111.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp111.ppd` | `/usr/local/share/cups/model/ricoh-sp111.ppd` |
| **SP 150 / SP 150w / SP 150SU** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp150.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp150.ppd` | `/usr/local/share/cups/model/ricoh-sp150.ppd` |
| **SP 200 / SP 201 / SP 204** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp200.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp200.ppd` | `/usr/local/share/cups/model/ricoh-sp200.ppd` |
| **SP 210 / SP 212 / SP 213 / SP 220** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp210.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp210.ppd` | `/usr/local/share/cups/model/ricoh-sp210.ppd` |
| **SP 210SU / SP 212SU MFP** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp210su.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp210su.ppd` | `/usr/local/share/cups/model/ricoh-sp210su.ppd` |
| **SP 230DNw / SP 230SFNw** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp230.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp230.ppd` | `/usr/local/share/cups/model/ricoh-sp230.ppd` |
| **SP 310 / SP 311 / SP 325 / SP 3710** | `/Library/Printers/PPDs/Contents/Resources/ricoh-sp310.ppd` | `/usr/share/ppd/cupsfilters/ricoh-sp310.ppd` | `/usr/local/share/cups/model/ricoh-sp310.ppd` |

#### Step 4: Register & Enable the Print Queue
```bash
# Example for Ricoh SP 210 on macOS:
QUEUE_NAME="Ricoh_SP_210_DDST"
DEVICE_URI="usb://RICOH/SP%20210%20DDST"
PPD_PATH="/Library/Printers/PPDs/Contents/Resources/ricoh-sp210.ppd"

sudo lpadmin -p "$QUEUE_NAME" -v "$DEVICE_URI" -P "$PPD_PATH" -E
sudo cupsenable "$QUEUE_NAME"
sudo cupsaccept "$QUEUE_NAME"
```

#### Step 5: Send a Test Print
```bash
echo "Test print from Ricoh Driver" | lpr -P "$QUEUE_NAME"
```

---

### Method 3: Via the CUPS Web Interface / GUI

Once you run `sudo make install`:
1. Open your browser: **[http://localhost:631](http://localhost:631)**
2. Go to **Administration** -> **Add Printer**.
3. Select your detected USB / Network Ricoh printer.
4. Under **Manufacturer**, select **Ricoh**.
5. Select your specific model (e.g., *Ricoh SP 111 DDST*, *Ricoh SP 210 DDST*, *Ricoh SP 310 DDST*).
6. Click **Add Printer** and set default options.

---

## Mobile & Network Printing (iOS AirPrint & Android)

You can share your USB-connected Ricoh printer with **any smartphone, tablet, or computer on your local Wi-Fi network**.

### Key Features
- **Always Discoverable**: The printer appears in your phone's print menu 24/7, even if the physical Ricoh printer is turned off or disconnected from USB.
- **Offline Spooling**: Print jobs sent from your phone are safely received and queued on your MacBook.
- **Automatic Printing on Connect**: As soon as you power ON the printer or plug the USB cable into your MacBook, all queued jobs print immediately.

### Enabling Network & Mobile Printing
Run the automated configuration script:
```bash
./enable_network_printing.sh
# or via Make:
make enable-sharing
```

To check status, connected IP addresses, and queued jobs:
```bash
./enable_network_printing.sh --status
# or:
make status-sharing
```

To disable network sharing and stop mDNS advertisement:
```bash
./enable_network_printing.sh --disable
# or:
make disable-sharing
```

### Printing from Devices
1. **iPhone & iPad (AirPrint)**:
   - Connect your iOS device to the same Wi-Fi network as your MacBook.
   - Tap **Share** -> **Print** in any app (Safari, Photos, Mail, Files).
   - Select **`Ricoh SP 200 (AirPrint)`** (or your detected model).
   - Tap **Print**.
2. **Android Phones & Tablets**:
   - Open any document or webpage -> tap **Print**.
   - Your Android device will discover the printer via the Default Print Service or Mopria over IPP.
3. **Other Computers (macOS, Windows, Linux)**:
   - Add a network printer using the IPP address:
     ```text
     ipp://<macbook-ip>:631/printers/Ricoh_SP_200_DDST
     ```

---

## Prerequisites & Dependencies

### macOS (Homebrew)
```bash
brew install cups jbigkit ghostscript libusb
```

### Debian / Ubuntu / Linux Mint / Raspberry Pi OS
```bash
sudo apt update
sudo apt install -y libcups2-dev libcupsimage2-dev libjbig-dev jbigkit-bin gcc ghostscript cups cups-client libusb-1.0-0-dev
```

### Fedora / RHEL / AlmaLinux
```bash
sudo dnf install -y cups-devel cups-libs jbigkit-devel jbigkit-libs gcc ghostscript libusb1-devel
```

### Arch Linux / Manjaro
```bash
sudo pacman -S --needed cups ghostscript jbigkit gcc libusb
```

---

## Troubleshooting Guide

### 1. File ".../rastertoricohddst" has insecure permissions (0100755/uid=501)
- **Cause**: On macOS, CUPS rejects filters located in user directories or Homebrew directories due to sandbox security.
- **Solution**: Run `sudo make install` or set root ownership:
  ```bash
  sudo chown -R root:wheel /Library/Printers/Ricoh
  sudo chmod 755 /Library/Printers/Ricoh/Filter/rastertoricohddst
  ```

### 2. Printer status shows Offline or Not Responding
- **Apple Silicon Accessory Prompt**: On macOS Ventura/Sonoma/Sequoia, check for the prompt **"Allow accessory to connect?"** or enable it in **System Settings -> Privacy & Security -> Allow accessories to connect**.
- **Check USB Connection**:
  - macOS: `/usr/libexec/cups/backend/usb`
  - Linux: `lsusb` and `lpinfo -v | grep -i ricoh`

### 3. Clearing Stuck Jobs
```bash
cancel -a
```

### 4. Ricoh SP 150 / 150w / 150SU / 150SUw Official macOS Driver Silently Fails to Print
- **Cause**: On macOS 14+ (Sonoma/Sequoia), CUPS sandboxing rejects filter binaries ending in `.app` (e.g., `/usr/libexec/cups/filter/RICOH_SP_150SUFilter.app`) referenced by the legacy official Ricoh Intel driver.
- **Recommended Solution**: Use this project's native open-source `rastertoricohlhpl` filter (`./setup.sh` with `ppd/ricoh-sp150.ppd`), which runs natively on both Apple Silicon (ARM64) and Intel Macs.
- **Workaround for Existing Official Intel Driver** *(contributed by **Maxim ([@maxrys](https://github.com/maxrys))** in [#1](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/1))*:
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

### 5. USB Jobs Stall or Fail with `usb ... error -71` on Linux (USB Hubs)
- **Cause**: On Linux, connecting LHPL/DDST printers (such as the Lenovo LJ2268 `17ef:5439`) through an unpowered or intermediate USB hub can cause bulk transfer stalls (`error -71`) mid-job.
- **Solution**: Connect the printer **directly to a host USB port** without an intermediate USB hub.

---

## Architecture & Technical Protocol

For the complete in-depth engineering specification, protocol breakdown, and sequence diagrams, refer to **[SYSTEM_DESIGN.md](SYSTEM_DESIGN.md)**.

```
                  +-----------------------------------------------------------+
                  |         Client Tier (Mobile, Desktop, Network IPP)        |
                  |     iOS AirPrint, Android Mopria, macOS, Linux, Windows   |
                  +-----------------------------+-----------------------------+
                                                |
                                                v
                  +-----------------------------------------------------------+
                  |                 CUPS Print Framework                      |
                  |        (Input: application/vnd.cups-raster)                |
                  |        ErrorPolicy: retry-current-job (Offline Hold)       |
                  +-----------------------------+-----------------------------+
                                                |
                                                v
                  +-----------------------------------------------------------+
                  |          rastertoricohddst (Native C Filter)              |
                  +-----------------------------------------------------------+
                  | 1. Model Profile & PPD parser (Tray, Duplex, Resolution)  |
                  | 2. Color Conversion Engine (1-bit Monochrome)             |
                  | 3. ITU-T T.82 JBIG1 Compression via libjbig               |
                  | 4. 64-bit Hardware Popcount Engine (DOTCOUNT)             |
                  | 5. PJL Stream Builder & Dynamic Header Injection          |
                  +-----------------------------+-----------------------------+
                                                |
                                                v
                  +-----------------------------------------------------------+
                  |          USB / Network (IPP / AppSocket) Backend          |
                  |                   Ricoh Laser Printer                     |
                  +-----------------------------------------------------------+
```

### Key Technical Innovations
1. **Universal Multi-Model Engine**: A single high-performance C filter handles all Ricoh monochrome laser families (SP 100 through SP 3710) using dynamic PPD parameterization.
2. **ITU-T T.82 JBIG1 Bi-Level Compression**: Employs `libjbig` with options `0x48` and order `0x03` to stream high-density binary stripes directly to the laser print engine.
3. **Hardware-Accelerated Dot Counting**: Utilizes `__builtin_popcountll` 64-bit CPU intrinsics to calculate per-page `@PJL SET DOTCOUNT=...` values across rasters with zero throughput bottleneck.
4. **macOS Imageable-Area Margin Alignment & OOM Safety**: Automatically pads macOS `cgpdftoraster` `ImagingBoundingBox` rasters to full-page dimensions (`pad_to_page`) to prevent top/left margin clipping, supports A4, Letter, Legal, A5, A6, JIS B5, and Executive paper sizes on DDST models, and aborts cleanly on JBIG allocation failures.
5. **Resilient Network Spooling**: Uses `retry-current-job` error policies and persistent mDNS LaunchAgents/Avahi services to allow 24/7 mobile print discovery and offline job retention until USB reconnect.

---

| File / Directory | Description |
|---|---|
| [`docs/REPOSITORY_AUDIT.md`](docs/REPOSITORY_AUDIT.md) | Full codebase, security, licence, and gap audit |
| [`docs/ROADMAP.md`](docs/ROADMAP.md) | Phased platform roadmap and honest implementation status |
| [`SUPPORTED_MODELS.md`](SUPPORTED_MODELS.md) | Evidence-backed hardware compatibility matrix |
| [`registry/devices.json`](registry/devices.json) | Machine-readable device compatibility registry |
| [`src/libricohwire/`](src/libricohwire/) | Shared error taxonomy, checked math, sanitization, and device quirks table |
| [`tools/ricoh_probe.c`](tools/ricoh_probe.c) | Read-only quirks lookup and protocol dry-run CLI (`ricoh-probe`) |
| [`tools/driverctl.py`](tools/driverctl.py) | Redacted diagnostics, report preview, registry & capture toolkit |
| [`SYSTEM_DESIGN.md`](SYSTEM_DESIGN.md) | Comprehensive technical architecture & system design document |
| [`rastertoricohddst.c`](rastertoricohddst.c) | Native universal C filter for Ricoh DDST laser printers |
| [`rastertoricohlhpl.c`](rastertoricohlhpl.c) | Native C filter for Ricoh SP 150 series (LHPL protocol) |
| [`rastertoricohgdi.c`](rastertoricohgdi.c) | Native C filter for Ricoh SP 210SU series (Binary GDI protocol) |
| [`rastertoricohjbig.c`](rastertoricohjbig.c) | Legacy SP 200 filter (maintained for backward compatibility) |
| [`gdi/`](gdi/) | Binary GDI packet framing and striped JBIG compression engine |
| [`scanner/`](scanner/) | Multifunction document scanner subsystem (`libricohscanner.a`, `ricoh-scan`) |
| [`web_interface.py`](web_interface.py) | Web-based print queue monitor and document scanner UI (`/scan`) |
| [`detect_printer.sh`](detect_printer.sh) | Automated hardware discovery & protocol identification utility |
| [`enable_network_printing.sh`](enable_network_printing.sh) | AirPrint & IPP network printing configuration utility |
| [`jbig/`](jbig/) | Vendored JBIG T.85 encoder sources |
| [`ppd/`](ppd/) | Adobe-compliant PPD library covering SP 100, 110, 150, 200, 210, 210SU, 230, 310 series |
| [`test_prints/`](test_prints/) | Wire-level raw print captures (`.prn`) and emulation logs for all 9 models |
| [`tests/`](tests/) | Unit, coverage, GDI, scanner, and network integration test suites |
| [`packaging/`](packaging/) | Packaging automation scripts (`.deb`, `.pkg`, `.tar.gz`) |
| [`setup.sh`](setup.sh) | Automated multi-model installer script |
| [`test_print.sh`](test_print.sh) | Single-page diagnostic test print script |
| [`uninstall.sh`](uninstall.sh) | Clean uninstallation script |
| [`Makefile`](Makefile) | Multi-platform build, packaging, and install system |
| [`.github/workflows/ci.yml`](.github/workflows/ci.yml) | Multi-OS GitHub Actions CI pipeline |
| [`.github/workflows/release.yml`](.github/workflows/release.yml) | Automated multi-format package release pipeline |
| [`AUTHORS.md`](AUTHORS.md) | Authors, upstream creators, and technical credits |
| [`LICENSE`](LICENSE) | MIT License |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | Contribution & reverse engineering guidelines |
| [`SECURITY.md`](SECURITY.md) | Security vulnerability disclosure policy |

---

## Testing & Quality Assurance

The project enforces strict code quality and integration testing:

```bash
# 1. Run unit test suite with strict >= 95% line coverage assertion
make test-coverage

# 2. Run Binary GDI unit tests & compression validation
make test-gdi

# 3. Run Multifunction Scanner protocol & mock runtime tests
make test-scanner

# 4. Run mobile & network printing integration tests
make test-network

# 5. Generate wire captures (.prn) and emulation logs for all 9 models
make test-prints

# 6. Send a single diagnostic test page to the registered printer
make test
# or:
./test_print.sh
```

---

## Building & Publishing Packages

### Local Package Generation
You can build packages locally using the Makefile:
```bash
# Build the native package for your OS (.pkg on macOS, .deb on Linux) + tarballs
make package

# Or build individual package formats
make package-deb     # Debian / Ubuntu package
make package-pkg     # macOS installer package
make package-tar     # Binary and source distribution archives
```
All generated packages and checksums will be saved to the `dist/` directory.

### Automated Publishing via GitHub Actions
Creating and pushing a git release tag automatically triggers the Release CI workflow:
```bash
git tag v0.3.0
git push origin v0.3.0
```
The workflow will compile binaries for Ubuntu and macOS, generate Debian packages (`.deb`), macOS installer packages (`.pkg`), standalone archives (`.tar.gz`), compute SHA-256 checksums, and publish them to GitHub Releases.

---

## Credits & Acknowledgements

This project is built upon the collaborative work and reverse-engineering contributions of the open-source community:

- **[Alexey (@madlynx)](https://github.com/madlynx)**: Creator of the `ricoh-sp100` project, pioneering open-source DDST protocol research and PJL framing analysis.
- **[Markus Kuhn](https://www.cl.cam.ac.uk/~mgk25/jbigkit/)**: Author of `jbigkit` (`libjbig`), the open-source ITU-T T.82 JBIG1 bi-level image compression library used to encode the raster streams.
- **[Oleh Sokhan (@o-sokhan)](https://github.com/o-sokhan)**: Contributed macOS `cgpdftoraster` imageable-area margin padding (`pad_to_page`, verified on Ricoh SP 203SFNw), JBIG OOM job abort handling, legacy SP 200 PPD naming collision fix, and A5/A6/JIS B5/Executive paper size support.
- **[Hongbin Yu (@glamic)](https://github.com/glamic)**: Extended and verified native LHPL support on the Lenovo LJ2268 (macOS Apple Silicon ARM64).
- **[Keith Leong (@keithubyte)](https://github.com/keithubyte)**: Verified Lenovo LJ2268 on Linux (Ubuntu 26.04 x86_64) and contributed the `rastertoricohlhpl` A5 physical page size & centering patch ([#9](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/9)).
- **[Maxim (@maxrys)](https://github.com/maxrys)**: Reported Ricoh SP 150SU compatibility and contributed the legacy official macOS `.app` filter workaround (`RICOH_SP_150{,w,SU,SUw}Filter`).
- **The CUPS & OpenPrinting Teams**: For developing and maintaining the open-source printing standards for macOS and Linux.

---

## Contributing

We welcome reports on new printer models, packet captures, feature requests, and pull requests. This project will continue to grow with community assistance and testing as more printers using the same or similar protocols are found, and as new features are requested by the community, we will actively consider and work on them. Please see [CONTRIBUTING.md](CONTRIBUTING.md) for full details.

---

## License

This project is licensed under the [MIT License](LICENSE).
