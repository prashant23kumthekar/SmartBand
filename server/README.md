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
