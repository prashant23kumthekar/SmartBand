# SmartBand OTA server

Python 3.11+ FastAPI service that stores, signs, and serves firmware packages
for the nRF52840 Promicro (`doc/BLE_OTA_Bootloader_Requirements.docx`).

Shared constants and error codes live in `btl/protocol/smartband_ota.json`.

## Run locally

```
python3.12 -m venv $HOME/ota-venv
source $HOME/ota-venv/bin/activate
pip install -r server/requirements.txt
export SMARTBAND_SIGNING_KEY=$PWD/btl/keys/root-ec-p256.pem
export SMARTBAND_ADMIN_TOKEN=dev-admin-token
cd server
PYTHONPATH=. uvicorn smartband_ota.app:app --host 127.0.0.1 --port 8080
```

TLS belongs on nginx or Caddy (`nginx.example.conf`). The app binds loopback.

## CLI

```
PYTHONPATH=server python -m smartband_ota.cli register-device --device-id band-001
PYTHONPATH=server python -m smartband_ota.cli upload --version 0.5.0 build/zephyr/zephyr.signed.bin
PYTHONPATH=server python -m smartband_ota.cli publish rel_YYYYMMDD_HHMMSS
```

## Tests

```
cd server
PYTHONPATH=. pytest -q
```

## Production

`deploy.sh` installs a systemd unit as user `smartband-ota`. Put the ECDSA
private key in `/etc/smartband/root-ec-p256.pem` mode 0600 (SRV-013, SRV-045).
Schedule `unattended-upgrades` on Ubuntu (SRV-046). Back up `SMARTBAND_DATA_DIR`
daily (SRV-052).

## Cloud APIs (plan ch.14/39)

Device-token authenticated (`Authorization: Bearer <device token>`):

- `POST /api/v1/devices/{id}/consent` / `GET .../consent` — consent ledger
  (purposes: `health_records`, `raw_strip`, `telemetry`; latest entry wins).
- `POST /api/v1/devices/{id}/records` — idempotent ingestion upsert on
  `(device_id, seq)`; requires `health_records` consent. Body:
  `{"records": [{"seq", "type" (0x01-0x0D), "ver", "utc_s", "payload_b64"}]}`.
- `GET /api/v1/devices/{id}/records?from_seq=&limit=` — data export.
- `DELETE /api/v1/devices/{id}/data` — delete records, raw strips, consent.
- `POST /api/v1/devices/{id}/raw-strips` / `DELETE .../raw-strips` —
  consented raw-strip pipeline (separate `raw_strip` consent and storage).

Firmware registry, release channels, staged rollouts, device registry and
telemetry are the pre-existing OTA endpoints above. OIDC user auth and the
ML/model registry are not implemented yet.
