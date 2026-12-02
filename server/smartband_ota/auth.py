from __future__ import annotations

import hmac
import secrets
from datetime import datetime, timedelta, timezone

from argon2 import PasswordHasher
from argon2.exceptions import VerifyMismatchError

from smartband_ota.settings import settings

_hasher = PasswordHasher()
_download_tokens: dict[str, tuple[str, datetime]] = {}


def hash_secret(value: str) -> str:
    return _hasher.hash(value)


def verify_secret(hashed: str, value: str) -> bool:
    try:
        return _hasher.verify(hashed, value)
    except VerifyMismatchError:
        return False


def new_token() -> str:
    return secrets.token_urlsafe(32)


def admin_ok(header: str | None) -> bool:
    if not header:
        return False
    token = header.removeprefix("Bearer ").strip()
    return hmac.compare_digest(token, settings.admin_token)


def issue_download_token(release_id: str, ttl_s: int | None = None) -> str:
    token = new_token()
    expiry = datetime.now(timezone.utc) + timedelta(seconds=ttl_s or settings.url_ttl_s)
    _download_tokens[token] = (release_id, expiry)
    return token


def consume_download_token(token: str, release_id: str) -> bool:
    item = _download_tokens.get(token)
    if item is None:
        return False
    stored_id, expiry = item
    if stored_id != release_id or expiry < datetime.now(timezone.utc):
        return False
    return True
