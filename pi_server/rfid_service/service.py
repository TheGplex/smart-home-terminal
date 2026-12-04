"""MQTT-Dienst: beantwortet RFID-Anfragen der Terminals.

Start:  python -m rfid_service.service [--config PFAD]

Protokoll siehe docs/protocol.md. Die Terminal-ID kommt aus dem Topic. Dass
ein Terminal nur unter seiner eigenen ID senden kann, stellt die
Mosquitto-ACL sicher.
"""

from __future__ import annotations

import argparse
import json
import logging
import signal

import paho.mqtt.client as mqtt

from . import config as config_mod
from .db import CardResult, Database

log = logging.getLogger("rfid_service")

REQUEST_TOPIC = "sht/terminal/+/rfid/request"
MAX_PAYLOAD = 256


def response_topic(terminal_id: str) -> str:
    return f"sht/terminal/{terminal_id}/rfid/response"


def terminal_from_topic(topic: str) -> str | None:
    parts = topic.split("/")
    if len(parts) == 5 and parts[0] == "sht" and parts[1] == "terminal" and parts[3:] == ["rfid", "request"]:
        return parts[2] or None
    return None


def process_request(db: Database, terminal_id: str, payload: bytes) -> dict:
    """Wertet eine Anfrage aus und liefert die Antwort als dict.

    Bewusst ohne MQTT, damit es sich direkt testen lässt.
    """
    if len(payload) > MAX_PAYLOAD:
        return CardResult("error", reason="payload_too_large").to_message(None)
    try:
        msg = json.loads(payload)
    except (UnicodeDecodeError, json.JSONDecodeError):
        return CardResult("error", reason="invalid_json").to_message(None)
    if not isinstance(msg, dict):
        return CardResult("error", reason="invalid_json").to_message(None)

    req = msg.get("req")
    if not isinstance(req, int) or isinstance(req, bool):
        req = None
    uid = msg.get("uid")
    if not isinstance(uid, str):
        return CardResult("error", reason="invalid_uid").to_message(req)

    return db.handle_card(terminal_id, uid).to_message(req)


class RfidService:
    def __init__(self, cfg: config_mod.Config):
        self.cfg = cfg
        self.db = Database(cfg.db_path, cfg.pepper)
        self.client = mqtt.Client(
            mqtt.CallbackAPIVersion.VERSION2, client_id="sht-rfid-service"
        )
        self.client.username_pw_set(cfg.mqtt_username, cfg.mqtt_password)
        self.client.reconnect_delay_set(min_delay=1, max_delay=30)
        self.client.on_connect = self._on_connect
        self.client.on_disconnect = self._on_disconnect
        self.client.on_message = self._on_message

    def _on_connect(self, client, userdata, flags, reason_code, properties):
        if reason_code.is_failure:
            log.error("MQTT-Verbindung abgelehnt: %s", reason_code)
            return
        log.info("Mit Broker %s:%d verbunden", self.cfg.mqtt_host, self.cfg.mqtt_port)
        client.subscribe(REQUEST_TOPIC, qos=1)

    def _on_disconnect(self, client, userdata, flags, reason_code, properties):
        if reason_code != 0:
            log.warning("Verbindung zum Broker verloren (%s), verbinde neu ...", reason_code)

    def _on_message(self, client, userdata, message):
        terminal_id = terminal_from_topic(message.topic)
        if terminal_id is None:
            return
        try:
            answer = process_request(self.db, terminal_id, message.payload)
        except Exception:
            log.exception("Fehler bei Anfrage von %s", terminal_id)
            answer = CardResult("error", reason="internal_error").to_message(None)

        # Die UID wird nie geloggt.
        log.info(
            "%s: %s %s", terminal_id, answer["result"], answer.get("name") or answer.get("reason", "")
        )
        client.publish(response_topic(terminal_id), json.dumps(answer), qos=1)

    def run(self) -> None:
        def stop(signum, frame):
            log.info("Beende ...")
            self.client.disconnect()

        signal.signal(signal.SIGTERM, stop)
        signal.signal(signal.SIGINT, stop)

        # connect_async: Läuft der Broker beim Start noch nicht, versucht es
        # loop_forever weiter, statt mit einer Exception abzubrechen.
        self.client.connect_async(self.cfg.mqtt_host, self.cfg.mqtt_port, keepalive=30)
        self.client.loop_forever(retry_first_connection=True)
        self.db.close()


def main() -> None:
    parser = argparse.ArgumentParser(description="RFID-Dienst des Smart-Home-Terminals")
    parser.add_argument("--config", help="Pfad zur TOML-Konfiguration")
    args = parser.parse_args()

    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    RfidService(config_mod.load(args.config)).run()


if __name__ == "__main__":
    main()
