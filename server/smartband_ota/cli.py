from __future__ import annotations

import json
from pathlib import Path

import click
import httpx

from smartband_ota.settings import settings


@click.group()
def main():
    """SmartBand OTA admin CLI (SRV-070)."""


@main.command()
@click.option("--base", default="http://127.0.0.1:8080")
@click.option("--token", default=lambda: settings.admin_token)
@click.option("--version", required=True)
@click.option("--hw-id", default="NRF52840-PM-A")
@click.option("--channel", default="stable")
@click.option("--notes", default="")
@click.argument("image", type=click.Path(exists=True, path_type=Path))
def upload(base, token, version, hw_id, channel, notes, image):
    files = {"firmware": image.open("rb")}
    data = {
        "version": version,
        "hw_id": hw_id,
        "channel": channel,
        "notes": notes,
    }
    r = httpx.post(
        f"{base}/api/v1/admin/releases",
        headers={"Authorization": f"Bearer {token}"},
        data=data,
        files=files,
        timeout=60.0,
    )
    r.raise_for_status()
    click.echo(json.dumps(r.json(), indent=2))


@main.command()
@click.option("--base", default="http://127.0.0.1:8080")
@click.option("--token", default=lambda: settings.admin_token)
@click.argument("release_id")
@click.option("--force", is_flag=True)
@click.option("--reason", default="")
def publish(base, token, release_id, force, reason):
    r = httpx.post(
        f"{base}/api/v1/admin/releases/{release_id}/publish",
        headers={"Authorization": f"Bearer {token}"},
        params={"force": force, "reason": reason},
        timeout=30.0,
    )
    r.raise_for_status()
    click.echo(json.dumps(r.json(), indent=2))


@main.command()
@click.option("--base", default="http://127.0.0.1:8080")
@click.option("--token", default=lambda: settings.admin_token)
@click.argument("release_id")
def withdraw(base, token, release_id):
    r = httpx.post(
        f"{base}/api/v1/admin/releases/{release_id}/withdraw",
        headers={"Authorization": f"Bearer {token}"},
        timeout=30.0,
    )
    r.raise_for_status()
    click.echo(json.dumps(r.json(), indent=2))


@main.command("register-device")
@click.option("--base", default="http://127.0.0.1:8080")
@click.option("--token", default=lambda: settings.admin_token)
@click.option("--device-id", required=True)
@click.option("--hw-id", default="NRF52840-PM-A")
def register_device(base, token, device_id, hw_id):
    r = httpx.post(
        f"{base}/api/v1/admin/devices",
        headers={"Authorization": f"Bearer {token}"},
        json={"device_id": device_id, "hw_id": hw_id},
        timeout=30.0,
    )
    r.raise_for_status()
    click.echo(json.dumps(r.json(), indent=2))


if __name__ == "__main__":
    main()
