from __future__ import annotations

import json
from functools import lru_cache
from pathlib import Path

SPEC_PATH = Path(__file__).resolve().parents[2] / "btl" / "protocol" / "smartband_ota.json"


@lru_cache(maxsize=1)
def load_spec() -> dict:
    return json.loads(SPEC_PATH.read_text(encoding="utf-8"))


def error_by_code(code: str) -> dict:
    for item in load_spec()["errors"]:
        if item["code"] == code:
            return item
    raise KeyError(code)


def error_envelope(code: str, message: str, request_id: str) -> dict:
    item = error_by_code(code)
    return {
        "code": code,
        "id": item["id"],
        "category": item["category"],
        "message": message,
        "retry": item["retry"],
        "request_id": request_id,
    }
