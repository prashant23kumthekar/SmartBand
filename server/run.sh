#!/usr/bin/env bash
# Launch the SmartBand OTA firmware server.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
REPO="$(CDPATH= cd -- "$ROOT/.." && pwd)"
cd "$ROOT"

PY="${PYTHON:-}"
if [[ -z "$PY" ]]; then
  if command -v python3.12 >/dev/null 2>&1; then
    PY=python3.12
  elif command -v python3 >/dev/null 2>&1; then
    PY=python3
  else
    echo "python3 is not on PATH." >&2
    exit 1
  fi
fi

VENV="${SMARTBAND_VENV:-$HOME/ota-venv}"
if [[ ! -x "$VENV/bin/uvicorn" ]]; then
  "$PY" -m venv "$VENV"
  "$VENV/bin/pip" install -U pip
  "$VENV/bin/pip" install -r "$ROOT/requirements.txt"
fi

export PYTHONPATH="$ROOT${PYTHONPATH:+:$PYTHONPATH}"
export SMARTBAND_ADMIN_TOKEN="${SMARTBAND_ADMIN_TOKEN:-dev-admin-token}"
export SMARTBAND_DATA_DIR="${SMARTBAND_DATA_DIR:-$ROOT/data}"

KEY="${SMARTBAND_SIGNING_KEY:-$REPO/btl/keys/root-ec-p256.pem}"
if [[ -f "$KEY" ]]; then
  export SMARTBAND_SIGNING_KEY="$KEY"
else
  echo "No signing key at $KEY (generate with imgtool; see btl/keys/README.md)." >&2
fi

HOST="${SMARTBAND_LISTEN_HOST:-0.0.0.0}"
PORT="${SMARTBAND_LISTEN_PORT:-8080}"

echo "OTA server http://${HOST}:${PORT}"
exec "$VENV/bin/uvicorn" smartband_ota.app:app --host "$HOST" --port "$PORT" "$@"
