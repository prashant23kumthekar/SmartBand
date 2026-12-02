from __future__ import annotations

import hashlib
from pathlib import Path

import pytest
from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric import ec
from fastapi.testclient import TestClient

from smartband_ota.db import init_db
from smartband_ota.settings import settings

_DEFAULT_DB = Path(__file__).resolve().parents[1] / "data" / "ota.sqlite3"


@pytest.fixture(autouse=True)
def _isolate_sqlite():
    _DEFAULT_DB.unlink(missing_ok=True)
    yield
    _DEFAULT_DB.unlink(missing_ok=True)


@pytest.fixture
def client(tmp_path, monkeypatch):
    key = ec.generate_private_key(ec.SECP256R1())
    pem = key.private_bytes(
        serialization.Encoding.PEM,
        serialization.PrivateFormat.PKCS8,
        serialization.NoEncryption(),
    )
    key_path = tmp_path / "root-ec-p256.pem"
    key_path.write_bytes(pem)
    data_dir = tmp_path / "data"
    monkeypatch.setattr(settings, "data_dir", data_dir)
    monkeypatch.setattr(settings, "signing_key", key_path)
    monkeypatch.setattr(settings, "admin_token", "test-admin")
    data_dir.mkdir(parents=True, exist_ok=True)
    (data_dir / "firmware").mkdir(exist_ok=True)
    init_db()
    from smartband_ota.app import app

    return TestClient(app)


def _admin(client: TestClient):
    return {"Authorization": "Bearer test-admin"}


def test_healthz(client: TestClient):
    r = client.get("/healthz")
    assert r.status_code == 200
    assert r.json()["status"] == "ok"


def test_upload_publish_and_device_update(client: TestClient):
    image = b"MCUBOOT" + bytes(512)
    files = {"firmware": ("zephyr.signed.bin", image, "application/octet-stream")}
    data = {"version": "1.0.0", "hw_id": "NRF52840-PM-A", "notes": "first"}
    r = client.post("/api/v1/admin/releases", headers=_admin(client), data=data, files=files)
    assert r.status_code == 200, r.text
    release_id = r.json()["release_id"]

    r = client.post(f"/api/v1/admin/releases/{release_id}/publish", headers=_admin(client))
    assert r.status_code == 200

    r = client.post(
        "/api/v1/admin/devices",
        headers=_admin(client),
        json={"device_id": "dev1", "hw_id": "NRF52840-PM-A"},
    )
    token = r.json()["token"]

    r = client.get(
        "/api/v1/devices/dev1/updates/latest",
        params={"hw_id": "NRF52840-PM-A", "current_version": "0.4.0", "channel": "stable"},
        headers={"Authorization": f"Bearer {token}"},
    )
    body = r.json()
    assert body["update_available"] is True
    assert body["version"] == "1.0.0"
    pkg = client.get(body["package_url"])
    assert pkg.status_code == 200
    digest = hashlib.sha256(pkg.content).hexdigest()
    assert digest == body["sha256"]

    r = client.post(
        f"/api/v1/devices/dev1/updates/{release_id}/status",
        headers={"Authorization": f"Bearer {token}"},
        json={"result": "success", "starting_version": "0.4.0", "target_version": "1.0.0"},
    )
    assert r.json()["ok"] is True

    r = client.post(f"/api/v1/admin/releases/{release_id}/withdraw", headers=_admin(client))
    assert r.json()["status"] == "withdrawn"
    r = client.get(
        "/api/v1/devices/dev1/updates/latest",
        params={"hw_id": "NRF52840-PM-A", "current_version": "0.4.0", "channel": "stable"},
        headers={"Authorization": f"Bearer {token}"},
    )
    assert r.json()["update_available"] is False


def test_withdraw_hides_release(client: TestClient):
    image = b"MCUBOOT" + bytes(512)
    files = {"firmware": ("zephyr.signed.bin", image, "application/octet-stream")}
    r = client.post(
        "/api/v1/admin/releases",
        headers=_admin(client),
        data={"version": "9.9.9", "hw_id": "NRF52840-PM-A", "channel": "beta"},
        files=files,
    )
    release_id = r.json()["release_id"]
    assert client.post(
        f"/api/v1/admin/releases/{release_id}/publish", headers=_admin(client)
    ).json()["status"] == "published"
    assert client.post(
        f"/api/v1/admin/releases/{release_id}/withdraw", headers=_admin(client)
    ).json()["status"] == "withdrawn"
    r = client.post(
        "/api/v1/admin/devices",
        headers=_admin(client),
        json={"device_id": "dev2", "hw_id": "NRF52840-PM-A", "channel": "beta"},
    )
    token = r.json()["token"]
    r = client.get(
        "/api/v1/devices/dev2/updates/latest",
        params={"hw_id": "NRF52840-PM-A", "current_version": "0.1.0", "channel": "beta"},
        headers={"Authorization": f"Bearer {token}"},
    )
    assert r.json()["update_available"] is False


def test_revoke_returns_e012(client: TestClient):
    r = client.post(
        "/api/v1/admin/devices",
        headers=_admin(client),
        json={"device_id": "dev3", "hw_id": "NRF52840-PM-A"},
    )
    token = r.json()["token"]
    client.post("/api/v1/admin/devices/dev3/revoke", headers=_admin(client))
    r = client.get(
        "/api/v1/devices/dev3/updates/latest",
        params={"hw_id": "NRF52840-PM-A", "current_version": "0.1.0"},
        headers={"Authorization": f"Bearer {token}"},
    )
    assert r.status_code == 401
    assert r.json()["code"] == "E-012"


def test_wrong_hw_id_rejected_on_upload(client: TestClient):
    files = {"firmware": ("x.bin", b"MCUBOOT" + bytes(512), "application/octet-stream")}
    r = client.post(
        "/api/v1/admin/releases",
        headers=_admin(client),
        data={"version": "1.0.0", "hw_id": "OTHER"},
        files=files,
    )
    assert r.status_code == 400
