#!/bin/sh
# Manual Ubuntu install (SRV-071). Run as root.
set -eu
ROOT="${1:-/opt/smartband}"
SRC="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"

id smartband-ota >/dev/null 2>&1 || useradd --system --home /var/lib/smartband-ota --shell /usr/sbin/nologin smartband-ota
install -d -o smartband-ota -g smartband-ota /var/lib/smartband-ota /etc/smartband
python3.12 -m venv "$ROOT/venv"
"$ROOT/venv/bin/pip" install -U pip
"$ROOT/venv/bin/pip" install -r "$SRC/requirements.txt"
cp -a "$SRC/smartband_ota" "$ROOT/server/smartband_ota"
install -m 0644 "$SRC/systemd/smartband-ota.service" /etc/systemd/system/smartband-ota.service
systemctl daemon-reload
systemctl enable --now smartband-ota
echo "OTA server listening on 127.0.0.1:8080. Put nginx in front for TLS."
