# Raspberry Pi OS / Small Linux Server Appliance Guide

This guide deploys `ricoh-universal-ddst-driver` as a local-first headless print server on Raspberry Pi OS (ARM64) or compatible small Linux boards.

> **Status:** `implemented_unverified` — Docker/systemd/udev templates are provided; physical Raspberry Pi ARM64 testing has not yet been recorded.

## 1. Deployment via Docker Compose (Recommended)

By default, `docker-compose.yml` binds CUPS to `127.0.0.1:631` (loopback only). To opt into LAN sharing, explicitly configure `CUPS_BIND=0.0.0.0` (only on a trusted private LAN) and set a strong `CUPS_ADMIN_PASSWORD` in `.env` (never commit `.env`).

```bash
# 1. Create a strong admin password locally (never use a default password)
echo "CUPS_ADMIN_PASSWORD=$(openssl rand -base64 18)" > .env
chmod 600 .env

# 2. Build and start locally bound to loopback
docker compose up -d --build

# 3. Verify CUPS is healthy
curl -fsS http://127.0.0.1:631/ >/dev/null && echo "OK"
```

## 2. Native systemd Service & udev Hotplug (Optional, Opt-In)

1. Install the driver package (`.deb` or `sudo ./setup.sh --no-share`).
2. Copy optional templates **only if you want automated hotplug resume / service management**:
   - `packaging/udev/99-ricoh-printers.rules` → `/etc/udev/rules.d/` (reload via `sudo udevadm control --reload-rules`).
   - `packaging/systemd/ricoh-print-server.service` → `/etc/systemd/system/` (enable only after review: `sudo systemctl enable --now ricoh-print-server.service`).

## 3. Resource Guidelines & Measurement Checklist

Measure on your exact board before setting production limits:
- Idle RAM (`systemctl status` / `docker stats`)
- Peak RAM during 600 DPI A4/Legal multi-page raster job
- CPU time per page (DDST vs LHPL vs Binary GDI)
- `/var/spool/cups` disk usage under disconnect
- Boot-to-ready time

## 4. Backup, Restore & Rollback

- Back up `/etc/cups/printers.conf`, `/etc/cups/cupsd.conf`, and `/var/lib/ricoh-driver/manifest`.
- Rollback with `sudo ./uninstall.sh` (removes only project-owned files recorded in the manifest).
- Do not enable port forwarding or expose port `631` / `5000` to the public internet.
