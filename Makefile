# ==============================================================================
# Ricoh Universal DDST/GDI/LHPL Driver Suite - Universal Makefile
# Supports: Linux, FreeBSD, OpenBSD, NetBSD, macOS (Darwin), Solaris/illumos, AIX
# Compatible with both GNU make (gmake) and BSD make (bmake / fmake)
# ==============================================================================

CC            ?= gcc
# Hardened, portable warning baseline (vendor jbig/ compiled separately so
# strict flags never get drowned by third-party conversion warnings).
CFLAGS        ?= -O2 -Wall -Wextra -Wformat=2 -Werror=format-security -fstack-protector-strong
VENDOR_CFLAGS ?= -O2 -Wall -Wextra -Wno-conversion -Wno-sign-conversion
FILTER         = rastertoricohddst
LEGACY_FILTER  = rastertoricohjbig
LHPL_FILTER    = rastertoricohlhpl
GDI_FILTER     = rastertoricohgdi
SCAN_BIN       = ricoh-scan
SCAN_LIB       = libricohscanner.a
WIRE_LIB       = libricohwire.a
PROBE_BIN      = ricoh-probe
SRC            = rastertoricohddst.c
PPD_DIR_SRC    = ppd
PRINTER       ?= Ricoh_SP_200_DDST
VERSION       ?= 0.3.0
DIST_DIR      ?= dist

# Universal include and library paths for Linux, BSDs, and macOS (Intel & Apple Silicon)
CPPFLAGS      += -I/usr/local/include -I/usr/pkg/include -I/opt/homebrew/include
LDFLAGS       += -L/usr/local/lib -L/usr/pkg/lib -L/opt/homebrew/lib
LIBS          ?= -lcups -lcupsimage -ljbig

.PHONY: all build scanner ricohwire probe pappl sane install uninstall register detect test test-coverage test-gdi test-scanner test-network test-os test-prints test-registry test-golden test-web test-driverctl test-core test-tools test-sanitizers enable-sharing disable-sharing status-sharing clean help package package-deb package-pkg package-tar dist

all: build scanner ricohwire probe

help:
	@echo "Ricoh Universal DDST/GDI/LHPL Driver Suite Makefile"
	@echo "--------------------------------------------------------"
	@echo "make build           - Compile the CUPS raster filter binaries"
	@echo "make scanner         - Build the core scanner library and CLI utility"
	@echo "sudo make install    - Install filters, scanner tools, and PPDs"
	@echo "sudo make register   - Register and enable default printer queue with CUPS"
	@echo "make detect          - Auto-detect connected Ricoh USB/Network printer & scanner models"
	@echo "make enable-sharing  - Enable AirPrint & IPP network printing for mobile devices"
	@echo "make status-sharing  - Check network sharing, queue, and mDNS status"
	@echo "make disable-sharing - Disable network sharing and stop mDNS advertisement"
	@echo "make test            - Send a test page to $(PRINTER)"
	@echo "make test-scanner    - Run Ricoh scanner protocol, layout & runtime mock tests"
	@echo "make test-gdi        - Run Ricoh binary GDI packet & JBIG compression unit tests"
	@echo "make test-coverage   - Run comprehensive unit & integration test suite with gcov"
	@echo "make test-network    - Run mobile & network printing integration tests"
	@echo "make test-os         - Run full cross-platform Multi-OS compatibility test suite"
	@echo "make test-prints     - Generate wire captures (.prn) and emulation logs for all models"
	@echo "sudo make uninstall  - Remove printer queue and driver files"
	@echo "make package         - Build OS-specific install package & distribution archives"
	@echo "make package-deb     - Build Debian/Ubuntu .deb package"
	@echo "make package-pkg     - Build macOS .pkg installer package"
	@echo "make package-tar     - Build portable release tarballs (.tar.gz)"
	@echo "make clean           - Remove compiled binaries and dist files"

build: $(FILTER) $(LEGACY_FILTER) $(LHPL_FILTER) $(GDI_FILTER)

$(FILTER): $(SRC)
	$(CC) $(CFLAGS) $(CPPFLAGS) $$(cups-config --cflags 2>/dev/null) $(LDFLAGS) -o $@ $< $(LIBS) $$(cups-config --libs 2>/dev/null)

$(LEGACY_FILTER): rastertoricohjbig.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $$(cups-config --cflags 2>/dev/null) $(LDFLAGS) -o $@ $< $(LIBS) $$(cups-config --libs 2>/dev/null)

jbig/jbig85.o: jbig/jbig85.c
	$(CC) $(VENDOR_CFLAGS) $(CPPFLAGS) -Ijbig -c -o jbig/jbig85.o jbig/jbig85.c

jbig/jbig_ar.o: jbig/jbig_ar.c
	$(CC) $(VENDOR_CFLAGS) $(CPPFLAGS) -Ijbig -c -o jbig/jbig_ar.o jbig/jbig_ar.c

$(LHPL_FILTER): rastertoricohlhpl.c jbig/jbig85.o jbig/jbig_ar.o
	$(CC) $(CFLAGS) $(CPPFLAGS) -Ijbig $$(cups-config --cflags 2>/dev/null) $(LDFLAGS) -o $@ rastertoricohlhpl.c jbig/jbig85.o jbig/jbig_ar.o $(LIBS) $$(cups-config --libs 2>/dev/null)

$(GDI_FILTER): rastertoricohgdi.c gdi/ricoh_gdi.c gdi/ricoh_jbig.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -Igdi $$(cups-config --cflags 2>/dev/null) $(LDFLAGS) -o $@ rastertoricohgdi.c gdi/ricoh_gdi.c gdi/ricoh_jbig.c $(LIBS) $$(cups-config --libs 2>/dev/null)

SCAN_SOURCES = scanner/ricoh_scanner.c scanner/ricoh_protocol.c scanner/ricoh_runtime.c scanner/ricoh_image.c
SCAN_OBJECTS = $(SCAN_SOURCES:.c=.o)

scanner/%.o: scanner/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -Iscanner -c -o $@ $<

$(SCAN_LIB): $(SCAN_OBJECTS)
	$(AR) rcs $@ $^

WIRE_SOURCES = src/libricohwire/common/ricoh_common.c src/libricohwire/common/device_quirks.c src/libricohwire/common/ricoh_raster.c src/libricohwire/common/ricoh_job.c src/libricohwire/common/ricoh_mock_transport.c
WIRE_OBJECTS = $(WIRE_SOURCES:.c=.o)

src/libricohwire/common/%.o: src/libricohwire/common/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -Isrc/libricohwire/include -c -o $@ $<

$(WIRE_LIB): $(WIRE_OBJECTS)
	$(AR) rcs $@ $^

ricohwire: $(WIRE_LIB)

probe: $(WIRE_LIB)
	$(CC) $(CFLAGS) $(CPPFLAGS) -Isrc/libricohwire/include -I. -o $(PROBE_BIN) tools/ricoh_probe.c gdi/ricoh_gdi.c $(WIRE_LIB)

pappl: $(WIRE_LIB)
	@if pkg-config --exists pappl 2>/dev/null; then \
		echo "Building experimental ricoh-pappl..."; \
		$(CC) $(CFLAGS) -DHAVE_PAPPL -Isrc/libricohwire/include $$(pkg-config --cflags pappl) -o ricoh-pappl src/pappl/ricoh_pappl.c $(WIRE_LIB) $$(pkg-config --libs pappl); \
	else \
		echo "libpappl not installed; skipping experimental ricoh-pappl build."; \
	fi

sane: $(SCAN_LIB)
	@if [ -f /usr/include/sane/sane.h ] || [ -f /opt/homebrew/include/sane/sane.h ]; then \
		echo "Building experimental libsane-ricohrtscan..."; \
		$(CC) $(CFLAGS) -fPIC -shared -DHAVE_SANE -Iscanner -o libsane-ricohrtscan.so src/sane/ricohrtscan.c $(SCAN_LIB); \
	else \
		echo "sane-backends headers not installed; skipping experimental SANE backend build."; \
	fi

scanner: $(SCAN_LIB)
	@if pkg-config --exists libusb-1.0 2>/dev/null || [ -f "/opt/homebrew/include/libusb-1.0/libusb.h" ] || [ -f "/usr/include/libusb-1.0/libusb.h" ]; then \
		echo "Building $(SCAN_BIN) with libusb-1.0..."; \
		$(CC) $(CFLAGS) $(CPPFLAGS) -Iscanner $$(pkg-config --cflags libusb-1.0 2>/dev/null || echo "-I/opt/homebrew/include -I/opt/homebrew/include/libusb-1.0") $(LDFLAGS) -o $(SCAN_BIN) scanner/ricoh_scan.c scanner/ricoh_usb_scanner.c $(SCAN_LIB) $$(pkg-config --libs libusb-1.0 2>/dev/null || echo "-L/opt/homebrew/lib -lusb-1.0"); \
	else \
		echo "Ricoh scanner core library ($(SCAN_LIB)) compiled successfully."; \
		echo "Install libusb-1.0-dev (Debian/Ubuntu) or 'brew install libusb' (macOS) to build standalone $(SCAN_BIN) CLI."; \
	fi

install: build
	@OS="$$(uname -s)"; \
	FDIR="$(FILTER_DIR)"; \
	PDIR="$(PPD_DIR)"; \
	if [ -z "$$FDIR" ]; then \
		if [ "$$OS" = "Darwin" ]; then \
			FDIR="/Library/Printers/Ricoh/Filter"; \
		elif command -v cups-config >/dev/null 2>&1; then \
			FDIR="$$(cups-config --serverbin 2>/dev/null)/filter"; \
		elif [ -d "/usr/local/libexec/cups/filter" ]; then \
			FDIR="/usr/local/libexec/cups/filter"; \
		elif [ -d "/usr/pkg/libexec/cups/filter" ]; then \
			FDIR="/usr/pkg/libexec/cups/filter"; \
		else \
			FDIR="/usr/lib/cups/filter"; \
		fi; \
	fi; \
	if [ -z "$$PDIR" ]; then \
		if [ "$$OS" = "Darwin" ]; then \
			PDIR="/Library/Printers/PPDs/Contents/Resources"; \
		elif [ -d "/usr/share/ppd/cupsfilters" ]; then \
			PDIR="/usr/share/ppd/cupsfilters"; \
		elif command -v cups-config >/dev/null 2>&1; then \
			PDIR="$$(cups-config --datadir 2>/dev/null)/model"; \
		elif [ -d "/usr/local/share/cups/model" ]; then \
			PDIR="/usr/local/share/cups/model"; \
		elif [ -d "/usr/pkg/share/cups/model" ]; then \
			PDIR="/usr/pkg/share/cups/model"; \
		else \
			PDIR="/usr/share/cups/model"; \
		fi; \
	fi; \
	echo "Installing to Filter Dir: $(DESTDIR)$$FDIR"; \
	echo "Installing to PPD Dir:    $(DESTDIR)$$PDIR"; \
	mkdir -p "$(DESTDIR)$$FDIR" "$(DESTDIR)$$PDIR"; \
	install -m 755 $(FILTER) "$(DESTDIR)$$FDIR/$(FILTER)"; \
	install -m 755 $(LEGACY_FILTER) "$(DESTDIR)$$FDIR/$(LEGACY_FILTER)"; \
	install -m 755 $(LHPL_FILTER) "$(DESTDIR)$$FDIR/$(LHPL_FILTER)"; \
	install -m 755 $(GDI_FILTER) "$(DESTDIR)$$FDIR/$(GDI_FILTER)"; \
	if [ -f "$(SCAN_BIN)" ]; then \
		mkdir -p "$(DESTDIR)/usr/local/bin"; \
		install -m 755 $(SCAN_BIN) "$(DESTDIR)/usr/local/bin/$(SCAN_BIN)"; \
	fi; \
	if [ "$$OS" = "Darwin" ]; then \
		for ppd in $(PPD_DIR_SRC)/*.ppd; do \
			if [ -f "$$ppd" ]; then \
				target="$(DESTDIR)$$PDIR/$$(basename "$$ppd")"; \
				sed "s|application/vnd.cups-raster 0 rastertoricohddst|application/vnd.cups-raster 0 $$FDIR/rastertoricohddst|g; s|application/vnd.cups-raster 0 rastertoricohjbig|application/vnd.cups-raster 0 $$FDIR/rastertoricohjbig|g; s|application/vnd.cups-raster 0 rastertoricohlhpl|application/vnd.cups-raster 0 $$FDIR/rastertoricohlhpl|g; s|application/vnd.cups-raster 0 rastertoricohgdi|application/vnd.cups-raster 0 $$FDIR/rastertoricohgdi|g" "$$ppd" > "$$target"; \
				chmod 644 "$$target"; \
			fi; \
		done; \
		chown -R root:wheel /Library/Printers/Ricoh "$(DESTDIR)$$PDIR"/ricoh-sp*.ppd 2>/dev/null || true; \
		xattr -d com.apple.quarantine "$(DESTDIR)$$FDIR/$(FILTER)" "$(DESTDIR)$$FDIR/$(LEGACY_FILTER)" "$(DESTDIR)$$FDIR/$(LHPL_FILTER)" "$(DESTDIR)$$FDIR/$(GDI_FILTER)" 2>/dev/null || true; \
	else \
		for ppd in $(PPD_DIR_SRC)/*.ppd; do \
			if [ -f "$$ppd" ]; then \
				install -m 644 "$$ppd" "$(DESTDIR)$$PDIR/"; \
			fi; \
		done; \
	fi; \
	echo "Filter and PPD library installed successfully."

register:
	@URI=""; \
	if command -v cups-config >/dev/null 2>&1; then \
		BACKEND_DIR="$$(cups-config --serverbin 2>/dev/null)/backend"; \
		if [ -x "$$BACKEND_DIR/usb" ]; then \
			URI=$$("$$BACKEND_DIR/usb" 2>/dev/null | grep -i ricoh | awk '{print $$2}' | head -1 || true); \
		fi; \
	fi; \
	if [ -z "$$URI" ] && [ -x "/usr/libexec/cups/backend/usb" ]; then \
		URI=$$(/usr/libexec/cups/backend/usb 2>/dev/null | grep -i ricoh | awk '{print $$2}' | head -1 || true); \
	fi; \
	if [ -z "$$URI" ] && [ -x "/usr/local/libexec/cups/backend/usb" ]; then \
		URI=$$(/usr/local/libexec/cups/backend/usb 2>/dev/null | grep -i ricoh | awk '{print $$2}' | head -1 || true); \
	fi; \
	if [ -z "$$URI" ] && [ -x "/usr/lib/cups/backend/usb" ]; then \
		URI=$$(/usr/lib/cups/backend/usb 2>/dev/null | grep -i ricoh | awk '{print $$2}' | head -1 || true); \
	fi; \
	if [ -z "$$URI" ]; then \
		URI=$$(lpinfo -v 2>/dev/null | grep -i ricoh | awk '{print $$2}' | head -1 || true); \
	fi; \
	if [ -z "$$URI" ]; then \
		URI=$$(lpinfo -v 2>/dev/null | grep -i usb | awk '{print $$2}' | head -1 || true); \
	fi; \
	if [ -z "$$URI" ]; then \
		echo "Note: Specific USB ID not discovered yet; registering with default 'usb://RICOH/SP%20200%20DDST'..."; \
		URI="usb://RICOH/SP%20200%20DDST"; \
	fi; \
	PPD_PATH=""; \
	for candidate in /Library/Printers/PPDs/Contents/Resources/ricoh-sp200.ppd \
	                 /usr/share/ppd/cupsfilters/ricoh-sp200.ppd \
	                 /usr/local/share/cups/model/ricoh-sp200.ppd \
	                 /usr/pkg/share/cups/model/ricoh-sp200.ppd \
	                 ppd/ricoh-sp200.ppd; do \
		if [ -f "$$candidate" ]; then PPD_PATH="$$candidate"; break; fi; \
	done; \
	lpadmin -x $(PRINTER) 2>/dev/null || true; \
	lpadmin -p $(PRINTER) -v "$$URI" -P "$$PPD_PATH" -E && \
	lpadmin -p $(PRINTER) -o printer-is-shared=true -o printer-error-policy=retry-current-job 2>/dev/null || true; \
	cupsenable $(PRINTER) 2>/dev/null || true; \
	cupsaccept $(PRINTER) 2>/dev/null || true; \
	echo "Printer '$(PRINTER)' registered and enabled at $$URI using $$PPD_PATH."

test:
	@echo "Sending test print to $(PRINTER)..."
	@{ \
		printf "========================================\n"; \
		printf "  Ricoh Universal DDST Test Page\n"; \
		printf "  Date: %s\n" "$$(date)"; \
		printf "  Driver: Native Universal DDST Filter\n"; \
		printf "========================================\n"; \
	} | lpr -P $(PRINTER)
	@echo "Job submitted."

test-coverage:
	@chmod +x tests/run_coverage.sh
	./tests/run_coverage.sh

test-scanner:
	@echo "Running Ricoh Scanner Unit & Mock Protocol Tests..."
	$(CC) $(CFLAGS) -Iscanner -o tests/scanner/runner_ricoh_scanner tests/scanner/test_ricoh_scanner.c scanner/ricoh_scanner.c scanner/ricoh_protocol.c
	./tests/scanner/runner_ricoh_scanner
	$(CC) $(CFLAGS) -Iscanner -o tests/scanner/runner_ricoh_protocol tests/scanner/test_ricoh_protocol.c scanner/ricoh_protocol.c scanner/ricoh_scanner.c
	./tests/scanner/runner_ricoh_protocol
	$(CC) $(CFLAGS) -Iscanner -o tests/scanner/runner_ricoh_runtime tests/scanner/test_ricoh_runtime.c scanner/ricoh_runtime.c
	./tests/scanner/runner_ricoh_runtime
	$(CC) $(CFLAGS) -Iscanner -o tests/scanner/runner_ricoh_image tests/scanner/test_ricoh_image.c scanner/ricoh_image.c
	./tests/scanner/runner_ricoh_image
	@rm -f tests/scanner/runner_*
	@echo "All Ricoh Scanner tests PASSED (100% Protocol & Layout Verified)!"

test-gdi:
	@echo "Running Ricoh Binary GDI Unit Tests..."
	$(CC) $(CFLAGS) -Igdi -o tests/test_unit_gdi tests/test_unit_gdi.c gdi/ricoh_gdi.c
	./tests/test_unit_gdi
	$(CC) $(CFLAGS) -Igdi $(CPPFLAGS) $(LDFLAGS) -o tests/test_unit_gdi_jbig tests/test_unit_gdi_jbig.c gdi/ricoh_jbig.c -ljbig
	./tests/test_unit_gdi_jbig
	@rm -f tests/test_unit_gdi tests/test_unit_gdi_jbig
	@echo "All Ricoh Binary GDI tests PASSED (100% Framing & JBIG Verified)!"

test-registry:
	python3 tests/test_registry.py

test-golden:
	python3 tests/test_golden_fixtures.py

test-web:
	@if [ -x .venv/bin/python ]; then \
		.venv/bin/python tests/test_web_security.py; \
	else \
		python3 tests/test_web_security.py; \
	fi

test-driverctl:
	python3 tests/test_driverctl.py

test-tools:
	python3 tests/test_tools.py

test-core: $(WIRE_LIB) $(SCAN_LIB)
	$(CC) $(CFLAGS) $(CPPFLAGS) -Isrc/libricohwire/include -Isrc/scan -Iscanner -o tests/runner_core_platform tests/unit/test_core_platform.c src/scan/scanner_core.c $(WIRE_LIB) $(SCAN_LIB)
	./tests/runner_core_platform
	@rm -f tests/runner_core_platform

test-sanitizers:
	@chmod +x tests/run_sanitizers.sh
	./tests/run_sanitizers.sh

test-network:
	@chmod +x tests/test_network_printing.sh
	./tests/test_network_printing.sh

test-os:
	@chmod +x tests/test_os_compatibility.sh
	./tests/test_os_compatibility.sh

test-prints:
	@chmod +x test_prints/generate_all.sh
	./test_prints/generate_all.sh

enable-sharing:
	@chmod +x enable_network_printing.sh
	./enable_network_printing.sh --enable --printer $(PRINTER)

disable-sharing:
	@chmod +x enable_network_printing.sh
	./enable_network_printing.sh --disable --printer $(PRINTER)

status-sharing:
	@chmod +x enable_network_printing.sh
	./enable_network_printing.sh --status --printer $(PRINTER)

detect:
	@chmod +x detect_printer.sh
	./detect_printer.sh

uninstall:
	lpadmin -x $(PRINTER) 2>/dev/null || true
	@FDIR="$(FILTER_DIR)"; \
	PDIR="$(PPD_DIR)"; \
	for f in "$$FDIR/$(FILTER)" "$$FDIR/$(LEGACY_FILTER)" "$$FDIR/$(LHPL_FILTER)" "$$FDIR/$(GDI_FILTER)" \
	         /Library/Printers/Ricoh/Filter/$(FILTER) /Library/Printers/Ricoh/Filter/$(LEGACY_FILTER) /Library/Printers/Ricoh/Filter/$(LHPL_FILTER) /Library/Printers/Ricoh/Filter/$(GDI_FILTER) \
	         /usr/lib/cups/filter/$(FILTER) /usr/lib/cups/filter/$(LEGACY_FILTER) /usr/lib/cups/filter/$(LHPL_FILTER) /usr/lib/cups/filter/$(GDI_FILTER) \
	         /usr/local/libexec/cups/filter/$(FILTER) /usr/local/libexec/cups/filter/$(LEGACY_FILTER) /usr/local/libexec/cups/filter/$(LHPL_FILTER) /usr/local/libexec/cups/filter/$(GDI_FILTER) \
	         /usr/pkg/libexec/cups/filter/$(FILTER) /usr/pkg/libexec/cups/filter/$(LEGACY_FILTER) /usr/pkg/libexec/cups/filter/$(LHPL_FILTER) /usr/pkg/libexec/cups/filter/$(GDI_FILTER) \
	         /usr/local/bin/$(SCAN_BIN) /usr/bin/$(SCAN_BIN); do \
		[ -n "$$f" ] && rm -f "$(DESTDIR)$$f" 2>/dev/null || true; \
	done; \
	for p in "$$PDIR" /Library/Printers/PPDs/Contents/Resources /usr/share/ppd/cupsfilters \
	         /usr/share/cups/model /usr/local/share/cups/model /usr/pkg/share/cups/model; do \
		[ -d "$$p" ] && rm -f "$(DESTDIR)$$p"/ricoh-sp*.ppd 2>/dev/null || true; \
	done; \
	if [ "$$(uname -s)" = "Darwin" ]; then \
		rm -rf /Library/Printers/Ricoh 2>/dev/null || true; \
	fi; \
	echo "Uninstalled."

package-tar:
	@chmod +x packaging/build_tarball.sh
	./packaging/build_tarball.sh "$(VERSION)" "$(DIST_DIR)"

package-deb:
	@chmod +x packaging/build_deb.sh
	./packaging/build_deb.sh "$(VERSION)" "$(DIST_DIR)"

package-pkg:
	@chmod +x packaging/build_pkg.sh
	./packaging/build_pkg.sh "$(VERSION)" "$(DIST_DIR)"

package:
	@OS="$$(uname -s)"; \
	if [ "$$OS" = "Darwin" ]; then \
		$(MAKE) package-pkg package-tar; \
	elif [ -f /etc/debian_version ]; then \
		$(MAKE) package-deb package-tar; \
	else \
		$(MAKE) package-tar; \
	fi

dist: package

docker-build:
	docker build -t ghcr.io/ankitsingh99/ricoh-universal-ddst-driver:$(VERSION) -t ghcr.io/ankitsingh99/ricoh-universal-ddst-driver:latest .

clean:
	rm -f $(FILTER) $(LEGACY_FILTER) $(LHPL_FILTER) $(GDI_FILTER) $(SCAN_BIN) $(SCAN_LIB) $(WIRE_LIB) $(PROBE_BIN) ricoh-pappl libsane-ricohrtscan.so scanner/*.o src/libricohwire/common/*.o jbig/*.o tests/generate_test_raster *.gcda *.gcno *.gcov *.o
	rm -rf $(DIST_DIR) build
