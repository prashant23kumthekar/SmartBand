from __future__ import annotations

import hashlib
import logging
import time
import uuid
from datetime import datetime, timezone
from typing import Annotated

from fastapi import Depends, FastAPI, File, Form, Header, HTTPException, Request, UploadFile
from fastapi.responses import FileResponse, JSONResponse, Response
from prometheus_client import CONTENT_TYPE_LATEST, Counter, Histogram, generate_latest
from pydantic import BaseModel, Field
from sqlalchemy.orm import Session

from smartband_ota import __version__
from smartband_ota.auth import (
    admin_ok,
    consume_download_token,
    hash_secret,
    issue_download_token,
    new_token,
    verify_secret,
)
from smartband_ota.db import (
    AuditLog,
    Device,
    Release,
    Rollout,
    SessionLocal,
    UpdateEvent,
    init_db,
)
from smartband_ota.packages import (
    build_manifest,
    make_package,
    semver_tuple,
    sha256_file,
)
from smartband_ota.settings import settings
from smartband_ota.spec import error_envelope, load_spec

log = logging.getLogger("smartband_ota")
REQUESTS = Counter("smartband_requests_total", "HTTP requests", ["path", "code"])
DOWNLOADS = Counter("smartband_downloads_total", "Package downloads")
ERRORS = Counter("smartband_errors_total", "API errors", ["code"])
LATENCY = Histogram("smartband_request_seconds", "Request latency")

app = FastAPI(title="SmartBand OTA", version=__version__)
_rate: dict[str, list[float]] = {}


def get_db():
    if SessionLocal is None:
        init_db()
    db = SessionLocal()
    try:
        yield db
    finally:
        db.close()


Db = Annotated[Session, Depends(get_db)]


class StatusBody(BaseModel):
    start_time: datetime | None = None
    end_time: datetime | None = None
    starting_version: str = ""
    target_version: str = ""
    result: str
    error_code: str = ""
    bytes_sent: int = 0
    duration_s: float = 0.0


class TelemetryBody(BaseModel):
    reset_reasons: list[str] = Field(default_factory=list)
    errors: list[str] = Field(default_factory=list)


class RolloutBody(BaseModel):
    release_id: str
    percent: int = 100
    allowlist: list[str] = Field(default_factory=list)


class RegisterBody(BaseModel):
    device_id: str
    hw_id: str
    serial: str = ""
    channel: str = "stable"


def _rate_limit(key: str, limit: int, window_s: float = 60.0) -> None:
    now = time.monotonic()
    bucket = [t for t in _rate.get(key, []) if now - t < window_s]
    if len(bucket) >= limit:
        raise HTTPException(status_code=429, detail="rate limited")
    bucket.append(now)
    _rate[key] = bucket


def _fail(status: int, code: str, message: str, request_id: str) -> JSONResponse:
    ERRORS.labels(code=code).inc()
    return JSONResponse(status_code=status, content=error_envelope(code, message, request_id))


def _offered(db: Session, device: Device, release: Release) -> bool:
    if release.status != "published":
        return False
    if release.hw_id != device.hw_id:
        return False
    if release.channel != device.channel:
        return False
    if semver_tuple(release.version) <= semver_tuple(device.current_version):
        return False
    rollout = (
        db.query(Rollout)
        .filter(Rollout.release_id == release.id)
        .order_by(Rollout.id.desc())
        .first()
    )
    if rollout is None:
        return True
    allow = [x for x in rollout.allowlist.split(",") if x]
    if allow:
        return device.id in allow
    digest = hashlib.sha256(device.id.encode()).digest()
    bucket = digest[0] % 100
    return bucket < rollout.percent


@app.middleware("http")
async def request_context(request: Request, call_next):
    request_id = request.headers.get("x-request-id", uuid.uuid4().hex[:12])
    request.state.request_id = request_id
    start = time.monotonic()
    response = await call_next(request)
    LATENCY.observe(time.monotonic() - start)
    REQUESTS.labels(path=request.url.path, code=str(response.status_code)).inc()
    response.headers["x-request-id"] = request_id
    return response


@app.on_event("startup")
def startup() -> None:
    logging.basicConfig(level=logging.INFO)
    init_db()
    log.info("ota server ready data_dir=%s", settings.data_dir)


@app.get("/healthz")
def healthz():
    return {"status": "ok", "version": __version__}


@app.get("/metrics")
def metrics():
    return Response(generate_latest(), media_type=CONTENT_TYPE_LATEST)


@app.post("/api/v1/admin/devices")
def register_device(body: RegisterBody, db: Db, authorization: str | None = Header(default=None)):
    if not admin_ok(authorization):
        raise HTTPException(status_code=401, detail="admin required")
    spec = load_spec()
    if body.hw_id != spec["hw_id"]:
        raise HTTPException(status_code=400, detail="unknown hardware id")
    token = new_token()
    device = Device(
        id=body.device_id,
        hw_id=body.hw_id,
        serial=body.serial,
        token_hash=hash_secret(token),
        channel=body.channel,
    )
    db.merge(device)
    db.add(AuditLog(actor="admin", action="register_device", detail=body.device_id))
    db.commit()
    return {"device_id": body.device_id, "token": token}


def _device(db: Session, device_id: str, authorization: str | None) -> Device | None:
    device = db.get(Device, device_id)
    if device is None or device.revoked:
        return None
    token = (authorization or "").removeprefix("Bearer ").strip()
    if not token or not verify_secret(device.token_hash, token):
        return None
    return device


@app.get("/api/v1/devices/{device_id}/updates/latest")
def latest_update(
    request: Request,
    device_id: str,
    db: Db,
    hw_id: str,
    current_version: str,
    channel: str = "stable",
    authorization: str | None = Header(default=None),
):
    _rate_limit(f"latest:{device_id}", 30)
    request_id = request.state.request_id
    device = _device(db, device_id, authorization)
    if device is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    device.current_version = current_version
    device.channel = channel
    db.commit()
    releases = (
        db.query(Release)
        .filter(Release.hw_id == hw_id, Release.channel == channel, Release.status == "published")
        .all()
    )
    releases.sort(key=lambda r: semver_tuple(r.version), reverse=True)
    chosen = next((r for r in releases if _offered(db, device, r)), None)
    if chosen is None:
        return {"update_available": False, "request_id": request_id}
    token = issue_download_token(chosen.id)
    return {
        "update_available": True,
        "release_id": chosen.id,
        "version": chosen.version,
        "hw_id": chosen.hw_id,
        "channel": chosen.channel,
        "size_bytes": chosen.size_bytes,
        "sha256": chosen.sha256,
        "signature_b64": chosen.signature_b64,
        "anti_rollback_counter": chosen.anti_rollback_counter,
        "min_bootloader_version": load_spec()["min_bootloader_version"],
        "release_notes": chosen.notes,
        "package_url": f"/api/v1/firmware/{chosen.id}/package?token={token}",
        "expires_at": datetime.now(timezone.utc).isoformat(),
        "request_id": request_id,
    }


@app.get("/api/v1/firmware/{release_id}/package")
def download_package(
    release_id: str,
    token: str,
    db: Db,
    request: Request,
):
    _rate_limit(f"dl:{token[:8]}", 20)
    request_id = request.state.request_id
    if not consume_download_token(token, release_id):
        return _fail(401, "E-012", "invalid or expired package token", request_id)
    release = db.get(Release, release_id)
    if release is None or release.status == "withdrawn":
        return _fail(404, "E-001", "release not available", request_id)
    path = settings.firmware_dir / release.filename
    if not path.exists():
        return _fail(404, "E-001", "package missing", request_id)
    DOWNLOADS.inc()
    file_size = path.stat().st_size
    range_header = request.headers.get("range")
    if range_header and range_header.startswith("bytes="):
        start_s, _, end_s = range_header.removeprefix("bytes=").partition("-")
        start = int(start_s or 0)
        end = int(end_s) if end_s else file_size - 1
        end = min(end, file_size - 1)
        with path.open("rb") as handle:
            handle.seek(start)
            data = handle.read(end - start + 1)
        return Response(
            content=data,
            status_code=206,
            media_type="application/zip",
            headers={
                "Content-Range": f"bytes {start}-{end}/{file_size}",
                "Accept-Ranges": "bytes",
            },
        )
    return FileResponse(path, media_type="application/zip", filename=release.filename)


@app.post("/api/v1/devices/{device_id}/updates/{release_id}/status")
def report_status(
    request: Request,
    device_id: str,
    release_id: str,
    body: StatusBody,
    db: Db,
    authorization: str | None = Header(default=None),
):
    request_id = request.state.request_id
    device = _device(db, device_id, authorization)
    if device is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    event = UpdateEvent(
        device_id=device_id,
        release_id=release_id,
        start_time=body.start_time,
        end_time=body.end_time,
        starting_version=body.starting_version,
        target_version=body.target_version,
        result=body.result,
        error_code=body.error_code,
        bytes_sent=body.bytes_sent,
        duration_s=body.duration_s,
    )
    db.add(event)
    if body.result == "success":
        device.current_version = body.target_version
    db.commit()
    return {"ok": True, "request_id": request_id}


@app.post("/api/v1/devices/{device_id}/telemetry")
def telemetry(
    request: Request,
    device_id: str,
    body: TelemetryBody,
    db: Db,
    authorization: str | None = Header(default=None),
):
    request_id = request.state.request_id
    device = _device(db, device_id, authorization)
    if device is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    db.add(
        AuditLog(
            actor=device_id,
            action="telemetry",
            detail=f"resets={len(body.reset_reasons)} errors={len(body.errors)}",
        )
    )
    db.commit()
    return {"ok": True, "request_id": request_id}


@app.post("/api/v1/admin/releases")
async def upload_release(
    db: Db,
    authorization: str | None = Header(default=None),
    version: str = Form(...),
    hw_id: str = Form(...),
    channel: str = Form("stable"),
    notes: str = Form(""),
    anti_rollback_counter: int = Form(1),
    min_version: str = Form("0.0.0"),
    firmware: UploadFile = File(...),
):
    if not admin_ok(authorization):
        raise HTTPException(status_code=401, detail="admin required")
    spec = load_spec()
    if hw_id != spec["hw_id"]:
        raise HTTPException(status_code=400, detail="hardware id mismatch")
    data = await firmware.read()
    if len(data) > settings.package_max_bytes:
        raise HTTPException(status_code=400, detail="file too large")
    if len(data) < 256:
        raise HTTPException(status_code=400, detail="file too small to be an image")
    release_id = f"rel_{datetime.now(timezone.utc).strftime('%Y%m%d_%H%M%S')}_{uuid.uuid4().hex[:6]}"
    raw_path = settings.firmware_dir / f"{release_id}.bin"
    pkg_path = settings.firmware_dir / f"{release_id}.zip"
    raw_path.write_bytes(data)
    digest = sha256_file(raw_path)
    manifest = build_manifest(
        version=version,
        hw_id=hw_id,
        size=len(data),
        sha256=digest,
        anti_rollback=anti_rollback_counter,
        notes=notes,
    )
    signature = make_package(raw_path, manifest, pkg_path)
    import base64

    release = Release(
        id=release_id,
        version=version,
        hw_id=hw_id,
        channel=channel,
        notes=notes,
        min_version=min_version,
        anti_rollback_counter=anti_rollback_counter,
        size_bytes=pkg_path.stat().st_size,
        sha256=sha256_file(pkg_path),
        signature_b64=base64.b64encode(signature).decode("ascii"),
        status="draft",
        filename=pkg_path.name,
    )
    db.add(release)
    db.add(AuditLog(actor="admin", action="upload", detail=release_id))
    db.commit()
    return {"release_id": release_id, "sha256": release.sha256, "status": "draft"}


def _set_status(db: Session, release_id: str, status: str, force: bool = False, reason: str = ""):
    release = db.get(Release, release_id)
    if release is None:
        raise HTTPException(status_code=404, detail="unknown release")
    if status == "published" and not force:
        others = (
            db.query(Release)
            .filter(
                Release.channel == release.channel,
                Release.status == "published",
                Release.hw_id == release.hw_id,
            )
            .all()
        )
        for other in others:
            if semver_tuple(release.version) <= semver_tuple(other.version):
                raise HTTPException(
                    status_code=409,
                    detail="version not greater than published release; pass force=1 with reason",
                )
    release.status = status
    db.add(AuditLog(actor="admin", action=status, detail=f"{release_id} {reason}"))
    db.commit()
    return {"release_id": release_id, "status": status}


@app.post("/api/v1/admin/releases/{release_id}/publish")
def publish(
    release_id: str,
    db: Db,
    force: bool = False,
    reason: str = "",
    authorization: str | None = Header(default=None),
):
    if not admin_ok(authorization):
        raise HTTPException(status_code=401, detail="admin required")
    return _set_status(db, release_id, "published", force=force, reason=reason)


@app.post("/api/v1/admin/releases/{release_id}/withdraw")
def withdraw(release_id: str, db: Db, authorization: str | None = Header(default=None)):
    if not admin_ok(authorization):
        raise HTTPException(status_code=401, detail="admin required")
    return _set_status(db, release_id, "withdrawn")


@app.post("/api/v1/admin/rollouts")
def create_rollout(body: RolloutBody, db: Db, authorization: str | None = Header(default=None)):
    if not admin_ok(authorization):
        raise HTTPException(status_code=401, detail="admin required")
    if db.get(Release, body.release_id) is None:
        raise HTTPException(status_code=404, detail="unknown release")
    rollout = Rollout(
        release_id=body.release_id,
        percent=body.percent,
        allowlist=",".join(body.allowlist),
    )
    db.add(rollout)
    db.add(AuditLog(actor="admin", action="rollout", detail=body.release_id))
    db.commit()
    return {"ok": True, "percent": body.percent}


@app.get("/api/v1/admin/devices")
def list_devices(db: Db, authorization: str | None = Header(default=None)):
    if not admin_ok(authorization):
        raise HTTPException(status_code=401, detail="admin required")
    rows = db.query(Device).all()
    return {
        "devices": [
            {
                "id": d.id,
                "hw_id": d.hw_id,
                "version": d.current_version,
                "channel": d.channel,
                "revoked": d.revoked,
            }
            for d in rows
        ]
    }


@app.post("/api/v1/admin/devices/{device_id}/revoke")
def revoke(device_id: str, db: Db, authorization: str | None = Header(default=None)):
    if not admin_ok(authorization):
        raise HTTPException(status_code=401, detail="admin required")
    device = db.get(Device, device_id)
    if device is None:
        raise HTTPException(status_code=404, detail="unknown device")
    device.revoked = True
    db.add(AuditLog(actor="admin", action="revoke", detail=device_id))
    db.commit()
    return {"ok": True, "revoked": True}


# --- Plan ch.14 cloud additions + ch.39 raw-strip pipeline -----------------
# Already present above (ch.14 firmware registry): admin device registry,
# release upload/publish/withdraw with channels, staged rollouts by percent
# and allowlist, device telemetry, update status. Added here, previously
# absent: record ingestion (idempotent upsert on (device_id, seq)), consent
# ledger, per-device data export/deletion, consented raw-strip pipeline.
# Not added: OIDC user auth and the ML/model registry (ch.14/39) - those
# need an identity-provider / product decision; device-token auth is reused.

import base64 as _base64
import binascii as _binascii

from smartband_ota.db import ConsentLedger, IngestedRecord, RawStrip

CONSENT_PURPOSES = ("health_records", "raw_strip", "telemetry")
MAX_RECORD_BATCH = 1000
MAX_RAW_STRIP_BYTES = 1024 * 1024


class RecordIn(BaseModel):
    seq: int = Field(ge=0)
    type: int = Field(ge=0x01, le=0x0D)
    ver: int = Field(default=1, ge=0, le=255)
    utc_s: int = Field(default=0, ge=0)
    payload_b64: str = ""


class RecordsBody(BaseModel):
    records: list[RecordIn] = Field(min_length=1, max_length=MAX_RECORD_BATCH)


class ConsentBody(BaseModel):
    purpose: str
    granted: bool
    policy_version: str = ""


class RawStripBody(BaseModel):
    strip_id: str = Field(min_length=1, max_length=64)
    reason: str = ""
    payload_b64: str


def _consent_granted(db: Session, device_id: str, purpose: str) -> bool:
    row = (
        db.query(ConsentLedger)
        .filter(
            ConsentLedger.device_id == device_id,
            ConsentLedger.purpose == purpose,
        )
        .order_by(ConsentLedger.id.desc())
        .first()
    )
    return bool(row and row.granted)


def _decode_b64(value: str, request_id: str) -> bytes | JSONResponse:
    try:
        return _base64.b64decode(value, validate=True)
    except (_binascii.Error, ValueError):
        return _fail(400, "E-001", "invalid base64 payload", request_id)


@app.post("/api/v1/devices/{device_id}/consent")
def set_consent(
    request: Request,
    device_id: str,
    body: ConsentBody,
    db: Db,
    authorization: str | None = Header(default=None),
):
    request_id = request.state.request_id
    if _device(db, device_id, authorization) is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    if body.purpose not in CONSENT_PURPOSES:
        return _fail(400, "E-001", f"unknown consent purpose {body.purpose}", request_id)
    db.add(
        ConsentLedger(
            device_id=device_id,
            purpose=body.purpose,
            granted=body.granted,
            policy_version=body.policy_version,
        )
    )
    db.add(
        AuditLog(
            actor=device_id,
            action="consent",
            detail=f"{body.purpose}={'granted' if body.granted else 'revoked'}",
        )
    )
    db.commit()
    return {"ok": True, "purpose": body.purpose, "granted": body.granted,
            "request_id": request_id}


@app.get("/api/v1/devices/{device_id}/consent")
def get_consent(
    request: Request,
    device_id: str,
    db: Db,
    authorization: str | None = Header(default=None),
):
    request_id = request.state.request_id
    if _device(db, device_id, authorization) is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    return {
        "consent": {p: _consent_granted(db, device_id, p) for p in CONSENT_PURPOSES},
        "request_id": request_id,
    }


@app.post("/api/v1/devices/{device_id}/records")
def ingest_records(
    request: Request,
    device_id: str,
    body: RecordsBody,
    db: Db,
    authorization: str | None = Header(default=None),
):
    """Idempotent ingestion upsert on (device_id, seq) (plan ch.13/14).

    Re-uploading a batch is safe: existing seqs count as duplicates and are
    left untouched, so the phone's upload queue can retry freely.
    """
    request_id = request.state.request_id
    _rate_limit(f"ingest:{device_id}", 120)
    if _device(db, device_id, authorization) is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    if not _consent_granted(db, device_id, "health_records"):
        return _fail(403, "E-012", "health_records consent not granted", request_id)
    accepted = 0
    duplicates = 0
    for record in body.records:
        payload = _decode_b64(record.payload_b64, request_id)
        if isinstance(payload, JSONResponse):
            db.rollback()
            return payload
        exists = (
            db.query(IngestedRecord)
            .filter(
                IngestedRecord.device_id == device_id,
                IngestedRecord.seq == record.seq,
            )
            .first()
        )
        if exists is not None:
            duplicates += 1
            continue
        db.add(
            IngestedRecord(
                device_id=device_id,
                seq=record.seq,
                record_type=record.type,
                record_ver=record.ver,
                utc_s=record.utc_s,
                payload=payload,
            )
        )
        accepted += 1
    db.commit()
    last_seq = (
        db.query(IngestedRecord.seq)
        .filter(IngestedRecord.device_id == device_id)
        .order_by(IngestedRecord.seq.desc())
        .first()
    )
    return {
        "ok": True,
        "accepted": accepted,
        "duplicates": duplicates,
        "last_seq": last_seq[0] if last_seq else None,
        "request_id": request_id,
    }


@app.get("/api/v1/devices/{device_id}/records")
def export_records(
    request: Request,
    device_id: str,
    db: Db,
    from_seq: int = 0,
    limit: int = 500,
    authorization: str | None = Header(default=None),
):
    """Data export (privacy centre, plan ch.12/14): oldest first, paged by seq."""
    request_id = request.state.request_id
    if _device(db, device_id, authorization) is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    limit = max(1, min(limit, MAX_RECORD_BATCH))
    rows = (
        db.query(IngestedRecord)
        .filter(
            IngestedRecord.device_id == device_id,
            IngestedRecord.seq >= from_seq,
        )
        .order_by(IngestedRecord.seq)
        .limit(limit)
        .all()
    )
    return {
        "records": [
            {
                "seq": r.seq,
                "type": r.record_type,
                "ver": r.record_ver,
                "utc_s": r.utc_s,
                "payload_b64": _base64.b64encode(r.payload or b"").decode("ascii"),
            }
            for r in rows
        ],
        "request_id": request_id,
    }


@app.delete("/api/v1/devices/{device_id}/data")
def delete_device_data(
    request: Request,
    device_id: str,
    db: Db,
    authorization: str | None = Header(default=None),
):
    """Per-user/device deletion (plan ch.14, DPDP/GDPR): records, raw strips
    and consent history. The device registration itself is admin-revoked
    separately so deletion cannot be used to escape a revocation."""
    request_id = request.state.request_id
    if _device(db, device_id, authorization) is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    counts = {}
    for model, name in (
        (IngestedRecord, "records"),
        (RawStrip, "raw_strips"),
        (ConsentLedger, "consent_entries"),
    ):
        counts[name] = (
            db.query(model).filter(model.device_id == device_id).delete()
        )
    db.add(AuditLog(actor=device_id, action="delete_data", detail=str(counts)))
    db.commit()
    return {"ok": True, "deleted": counts, "request_id": request_id}


@app.post("/api/v1/devices/{device_id}/raw-strips")
def upload_raw_strip(
    request: Request,
    device_id: str,
    body: RawStripBody,
    db: Db,
    authorization: str | None = Header(default=None),
):
    """Consented raw-strip pipeline (plan ch.39): separate consent purpose,
    separate storage, idempotent on (device_id, strip_id)."""
    request_id = request.state.request_id
    _rate_limit(f"strip:{device_id}", 60)
    if _device(db, device_id, authorization) is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    if not _consent_granted(db, device_id, "raw_strip"):
        return _fail(403, "E-012", "raw_strip consent not granted", request_id)
    payload = _decode_b64(body.payload_b64, request_id)
    if isinstance(payload, JSONResponse):
        return payload
    if len(payload) > MAX_RAW_STRIP_BYTES:
        return _fail(400, "E-001", "raw strip too large", request_id)
    exists = (
        db.query(RawStrip)
        .filter(RawStrip.device_id == device_id, RawStrip.strip_id == body.strip_id)
        .first()
    )
    if exists is not None:
        return {"ok": True, "duplicate": True, "strip_id": body.strip_id,
                "request_id": request_id}
    db.add(
        RawStrip(
            device_id=device_id,
            strip_id=body.strip_id,
            reason=body.reason,
            payload=payload,
        )
    )
    db.commit()
    return {"ok": True, "duplicate": False, "strip_id": body.strip_id,
            "request_id": request_id}


@app.delete("/api/v1/devices/{device_id}/raw-strips")
def delete_raw_strips(
    request: Request,
    device_id: str,
    db: Db,
    authorization: str | None = Header(default=None),
):
    """One-tap raw-strip delete (plan ch.39), independent of record data."""
    request_id = request.state.request_id
    if _device(db, device_id, authorization) is None:
        return _fail(401, "E-012", "revoked or unknown device", request_id)
    deleted = db.query(RawStrip).filter(RawStrip.device_id == device_id).delete()
    db.add(AuditLog(actor=device_id, action="delete_raw_strips",
                    detail=str(deleted)))
    db.commit()
    return {"ok": True, "deleted": deleted, "request_id": request_id}
