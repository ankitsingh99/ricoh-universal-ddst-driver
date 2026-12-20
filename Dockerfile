# ==============================================================================
# Ricoh Universal DDST/GDI/LHPL CUPS Network Print Server Container
# Registry: ghcr.io/ankitsingh99/ricoh-universal-ddst-driver
#
# Security defaults:
#   - Binds to localhost:631 inside the container unless CUPS_BIND=0.0.0.0 is
#     explicitly set by the operator.
#   - No hardcoded admin password. Set CUPS_ADMIN_PASSWORD to enable cupsadmin.
# ==============================================================================

FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc \
    make \
    libc6-dev \
    libcups2-dev \
    libcupsimage2-dev \
    libjbig-dev \
    libusb-1.0-0-dev \
    pkg-config \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .
RUN make clean && make CFLAGS="-O2 -Wall -Wextra" all

FROM debian:bookworm-slim

LABEL org.opencontainers.image.title="Ricoh Universal DDST/GDI/LHPL Driver CUPS Server" \
      org.opencontainers.image.description="Local-first CUPS Print Server with pre-installed Ricoh DDST/GDI/LHPL driver suite" \
      org.opencontainers.image.url="https://github.com/ankitsingh99/ricoh-universal-ddst-driver" \
      org.opencontainers.image.source="https://github.com/ankitsingh99/ricoh-universal-ddst-driver" \
      org.opencontainers.image.licenses="MIT"

RUN apt-get update && apt-get install -y --no-install-recommends \
    cups \
    cups-client \
    cups-filters \
    ghostscript \
    libjbig0 \
    jbigkit-bin \
    libusb-1.0-0 \
    usbutils \
    && rm -rf /var/lib/apt/lists/*

COPY --from=builder /src/rastertoricohddst /usr/lib/cups/filter/rastertoricohddst
COPY --from=builder /src/rastertoricohjbig /usr/lib/cups/filter/rastertoricohjbig
COPY --from=builder /src/rastertoricohlhpl /usr/lib/cups/filter/rastertoricohlhpl
COPY --from=builder /src/rastertoricohgdi /usr/lib/cups/filter/rastertoricohgdi
COPY --from=builder /src/ricoh-scan /usr/bin/ricoh-scan
RUN chmod 755 /usr/lib/cups/filter/rastertoricoh* /usr/bin/ricoh-scan

COPY ppd/*.ppd /usr/share/ppd/cupsfilters/
RUN chmod 644 /usr/share/ppd/cupsfilters/ricoh-sp*.ppd

RUN useradd -r -G lpadmin -M cupsadmin && passwd -l cupsadmin

RUN cat << 'EOF' > /usr/local/bin/ricoh-cups-entrypoint.sh
#!/bin/sh
set -eu
if [ -n "${CUPS_ADMIN_PASSWORD:-}" ]; then
    echo "cupsadmin:${CUPS_ADMIN_PASSWORD}" | chpasswd
fi
if [ "${CUPS_BIND:-127.0.0.1}" = "0.0.0.0" ]; then
    sed -i 's/^Listen localhost:631/Port 631/' /etc/cups/cupsd.conf
    grep -q '^ServerAlias ' /etc/cups/cupsd.conf || echo "ServerAlias *" >> /etc/cups/cupsd.conf
fi
exec /usr/sbin/cupsd -f
EOF
RUN chmod 755 /usr/local/bin/ricoh-cups-entrypoint.sh

EXPOSE 631

HEALTHCHECK --interval=30s --timeout=5s --start-period=5s --retries=3 \
    CMD lpstat -r || exit 1

ENTRYPOINT ["/usr/local/bin/ricoh-cups-entrypoint.sh"]
