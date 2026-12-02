from pathlib import Path

from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(env_prefix="SMARTBAND_", extra="ignore", frozen=False)

    data_dir: Path = Path(__file__).resolve().parents[1] / "data"
    signing_key: Path = Path(__file__).resolve().parents[2] / "btl" / "keys" / "root-ec-p256.pem"
    admin_token: str = "dev-admin-token"
    listen_host: str = "127.0.0.1"
    listen_port: int = 8080
    package_max_bytes: int = 400 * 1024
    url_ttl_s: int = 3600
    history_months: int = 12

    @property
    def firmware_dir(self) -> Path:
        return self.data_dir / "firmware"

    @property
    def db_path(self) -> Path:
        return self.data_dir / "ota.sqlite3"


settings = Settings()
