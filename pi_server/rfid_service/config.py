"""Lädt die Konfiguration aus einer TOML-Datei.

Geheimnisse (MQTT-Passwort, Pepper) stehen nicht in der TOML-Datei selbst,
sondern in eigenen Dateien mit Rechten 0600. So kann die Konfiguration
gelesen und versioniert werden, ohne die Geheimnisse preiszugeben.
"""

from __future__ import annotations

import os
import tomllib
from dataclasses import dataclass
from pathlib import Path

DEFAULT_CONFIG = Path("/etc/sht/rfid_service.toml")


@dataclass(frozen=True)
class Config:
    mqtt_host: str
    mqtt_port: int
    mqtt_username: str
    mqtt_password: str
    db_path: Path
    pepper: bytes


def _read_secret(path: str) -> str:
    return Path(path).read_text(encoding="utf-8").strip()


def load(path: str | Path | None = None) -> Config:
    path = Path(path or os.environ.get("SHT_CONFIG", DEFAULT_CONFIG))
    with open(path, "rb") as f:
        raw = tomllib.load(f)

    mqtt = raw.get("mqtt", {})
    db = raw.get("database", {})

    try:
        pepper = bytes.fromhex(_read_secret(db["pepper_file"]))
    except ValueError as e:
        raise SystemExit("Pepper-Datei muss Hex enthalten (openssl rand -hex 32)") from e

    return Config(
        mqtt_host=mqtt.get("host", "localhost"),
        mqtt_port=int(mqtt.get("port", 1883)),
        mqtt_username=mqtt.get("username", "server"),
        mqtt_password=_read_secret(mqtt["password_file"]),
        db_path=Path(db.get("path", "/var/lib/sht/rfid.db")),
        pepper=pepper,
    )
