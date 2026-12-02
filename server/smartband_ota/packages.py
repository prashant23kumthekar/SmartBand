from __future__ import annotations

import hashlib
import io
import json
import zipfile
from datetime import datetime, timezone
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils

from smartband_ota.settings import settings
from smartband_ota.spec import load_spec


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def load_private_key():
    pem = settings.signing_key.read_bytes()
    return serialization.load_pem_private_key(pem, password=None)


def sign_digest(digest: bytes) -> bytes:
    key = load_private_key()
    return key.sign(digest, ec.ECDSA(utils.Prehashed(hashes.SHA256())))


def verify_digest(public_pem: bytes, digest: bytes, signature: bytes) -> bool:
    key = serialization.load_pem_public_key(public_pem)
    try:
        key.verify(signature, digest, ec.ECDSA(utils.Prehashed(hashes.SHA256())))
        return True
    except Exception:
        return False


def semver_tuple(version: str) -> tuple[int, ...]:
    parts = []
    for item in version.split("."):
        digits = "".join(ch for ch in item if ch.isdigit())
        parts.append(int(digits or "0"))
    return tuple(parts)


def build_manifest(*, version: str, hw_id: str, size: int, sha256: str,
                   anti_rollback: int, notes: str) -> dict:
    spec = load_spec()
    return {
        "format_version": 1,
        "hw_id": hw_id,
        "firmware_version": version,
        "min_bootloader_version": spec["min_bootloader_version"],
        "anti_rollback_counter": anti_rollback,
        "binary_size": size,
        "sha256": sha256,
        "build_timestamp": datetime.now(timezone.utc).isoformat(),
        "build_id": sha256[:16],
        "release_notes": notes,
    }


def make_package(binary: Path, manifest: dict, dest: Path) -> bytes:
    payload = json.dumps(manifest, separators=(",", ":"), sort_keys=True).encode("utf-8")
    digest = hashlib.sha256(payload + bytes.fromhex(manifest["sha256"])).digest()
    signature = sign_digest(digest)
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.write(binary, arcname="firmware.bin")
        zf.writestr("manifest.json", payload)
        zf.writestr("manifest.sig", signature)
    data = buf.getvalue()
    dest.write_bytes(data)
    return signature


def parse_package(data: bytes) -> tuple[dict, bytes, bytes]:
    with zipfile.ZipFile(io.BytesIO(data)) as zf:
        manifest = json.loads(zf.read("manifest.json"))
        binary = zf.read("firmware.bin")
        signature = zf.read("manifest.sig")
    return manifest, binary, signature
