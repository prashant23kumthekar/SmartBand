"""Plan ch.14/39 additions: ingestion, consent ledger, deletion, raw strips."""
from __future__ import annotations

import base64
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


def _device(client: TestClient, device_id: str) -> dict:
    r = client.post(
        "/api/v1/admin/devices",
        headers={"Authorization": "Bearer test-admin"},
        json={"device_id": device_id, "hw_id": "NRF52840-PM-A"},
    )
    assert r.status_code == 200, r.text
    return {"Authorization": f"Bearer {r.json()['token']}"}


def _grant(client, device_id, headers, purpose):
    r = client.post(
        f"/api/v1/devices/{device_id}/consent",
        headers=headers,
        json={"purpose": purpose, "granted": True, "policy_version": "v1"},
    )
    assert r.status_code == 200, r.text


def _record(seq: int, rtype: int = 0x01) -> dict:
    return {
        "seq": seq,
        "type": rtype,
        "ver": 2,
        "utc_s": 1767225600 + seq * 60,
        "payload_b64": base64.b64encode(bytes([seq % 256]) * 19).decode(),
    }


def test_ingestion_requires_consent_then_is_idempotent(client):
    headers = _device(client, "ing1")
    batch = {"records": [_record(s) for s in range(1, 6)]}

    r = client.post("/api/v1/devices/ing1/records", headers=headers, json=batch)
    assert r.status_code == 403

    _grant(client, "ing1", headers, "health_records")
    r = client.post("/api/v1/devices/ing1/records", headers=headers, json=batch)
    assert r.status_code == 200, r.text
    assert r.json()["accepted"] == 5
    assert r.json()["duplicates"] == 0
    assert r.json()["last_seq"] == 5

    # At-least-once upload queue retry: same batch again, plus one new seq.
    retry = {"records": [_record(s) for s in range(1, 7)]}
    r = client.post("/api/v1/devices/ing1/records", headers=headers, json=retry)
    assert r.json()["accepted"] == 1
    assert r.json()["duplicates"] == 5
    assert r.json()["last_seq"] == 6

    r = client.get("/api/v1/devices/ing1/records", headers=headers,
                   params={"from_seq": 4, "limit": 2})
    seqs = [row["seq"] for row in r.json()["records"]]
    assert seqs == [4, 5]
    assert r.json()["records"][0]["payload_b64"] == _record(4)["payload_b64"]


def test_ingestion_rejects_bad_type_and_bad_base64(client):
    headers = _device(client, "ing2")
    _grant(client, "ing2", headers, "health_records")
    r = client.post("/api/v1/devices/ing2/records", headers=headers,
                    json={"records": [_record(1, rtype=0x7F)]})
    assert r.status_code == 422
    bad = _record(1)
    bad["payload_b64"] = "not!base64"
    r = client.post("/api/v1/devices/ing2/records", headers=headers,
                    json={"records": [bad]})
    assert r.status_code == 400


def test_consent_ledger_latest_wins_and_unknown_purpose_rejected(client):
    headers = _device(client, "ing3")
    _grant(client, "ing3", headers, "health_records")
    r = client.get("/api/v1/devices/ing3/consent", headers=headers)
    assert r.json()["consent"]["health_records"] is True
    assert r.json()["consent"]["raw_strip"] is False

    client.post("/api/v1/devices/ing3/consent", headers=headers,
                json={"purpose": "health_records", "granted": False})
    r = client.get("/api/v1/devices/ing3/consent", headers=headers)
    assert r.json()["consent"]["health_records"] is False
    r = client.post("/api/v1/devices/ing3/records", headers=headers,
                    json={"records": [_record(1)]})
    assert r.status_code == 403

    r = client.post("/api/v1/devices/ing3/consent", headers=headers,
                    json={"purpose": "marketing", "granted": True})
    assert r.status_code == 400


def test_raw_strip_needs_separate_consent_and_deletes_independently(client):
    headers = _device(client, "ing4")
    _grant(client, "ing4", headers, "health_records")
    strip = {"strip_id": "strip-1", "reason": "rhythm",
             "payload_b64": base64.b64encode(b"\x01\x02\x03").decode()}
    r = client.post("/api/v1/devices/ing4/raw-strips", headers=headers, json=strip)
    assert r.status_code == 403  # health_records consent is not enough

    _grant(client, "ing4", headers, "raw_strip")
    r = client.post("/api/v1/devices/ing4/raw-strips", headers=headers, json=strip)
    assert r.json()["duplicate"] is False
    r = client.post("/api/v1/devices/ing4/raw-strips", headers=headers, json=strip)
    assert r.json()["duplicate"] is True

    r = client.delete("/api/v1/devices/ing4/raw-strips", headers=headers)
    assert r.json()["deleted"] == 1


def test_delete_device_data_removes_records_strips_and_consent(client):
    headers = _device(client, "ing5")
    _grant(client, "ing5", headers, "health_records")
    _grant(client, "ing5", headers, "raw_strip")
    client.post("/api/v1/devices/ing5/records", headers=headers,
                json={"records": [_record(1), _record(2)]})
    client.post("/api/v1/devices/ing5/raw-strips", headers=headers,
                json={"strip_id": "s1",
                      "payload_b64": base64.b64encode(b"x").decode()})

    r = client.delete("/api/v1/devices/ing5/data", headers=headers)
    assert r.status_code == 200, r.text
    assert r.json()["deleted"]["records"] == 2
    assert r.json()["deleted"]["raw_strips"] == 1
    assert r.json()["deleted"]["consent_entries"] == 2

    r = client.get("/api/v1/devices/ing5/records", headers=headers)
    assert r.json()["records"] == []
    r = client.get("/api/v1/devices/ing5/consent", headers=headers)
    assert r.json()["consent"]["health_records"] is False


def test_new_endpoints_require_device_token(client):
    _device(client, "ing6")
    for method, path in [
        ("POST", "/api/v1/devices/ing6/records"),
        ("GET", "/api/v1/devices/ing6/records"),
        ("GET", "/api/v1/devices/ing6/consent"),
        ("DELETE", "/api/v1/devices/ing6/data"),
        ("DELETE", "/api/v1/devices/ing6/raw-strips"),
    ]:
        r = client.request(method, path,
                           json={"records": [_record(1)]} if method == "POST" else None)
        assert r.status_code == 401, (method, path, r.text)
