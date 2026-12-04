"""MQTT service of the central server: card checks, sessions and presence.

Start:  python -m rfid_service.service [--config PATH]

See docs/protocol.md for the protocol. The terminal ID is taken from the
topic; the Mosquitto ACL ensures a terminal can only publish under its own ID.

Threads: paho receives in its own network thread and only puts messages into
a queue. Database access, replies and the evening logout all run in the main
thread, so the SQLite connection is never used concurrently.
"""

from __future__ import annotations

import argparse
import json
import logging
import queue
import signal
import threading
from datetime import date, datetime, time

import paho.mqtt.client as mqtt

from . import config as config_mod
from .db import CardResult, Database

log = logging.getLogger("rfid_service")

REQUEST_TOPIC = "sht/terminal/+/+/request"
PRESENCE_TOPIC = "sht/presence"
KINDS = ("rfid", "session")
MAX_PAYLOAD = 256


def response_topic(terminal_id: str, kind: str) -> str:
    return f"sht/terminal/{terminal_id}/{kind}/response"


def parse_topic(topic: str) -> tuple[str, str] | None:
    """'sht/terminal/<id>/<kind>/request' -> (id, kind), otherwise None."""
    parts = topic.split("/")
    if (len(parts) == 5 and parts[0] == "sht" and parts[1] == "terminal"
            and parts[2] and parts[3] in KINDS and parts[4] == "request"):
        return parts[2], parts[3]
    return None


def _decode(payload: bytes) -> tuple[dict | None, int | None, str | None]:
    """Validate a JSON request. Returns (message, req, error_reason)."""
    if len(payload) > MAX_PAYLOAD:
        return None, None, "payload_too_large"
    try:
        msg = json.loads(payload)
    except (UnicodeDecodeError, json.JSONDecodeError):
        return None, None, "invalid_json"
    if not isinstance(msg, dict):
        return None, None, "invalid_json"
    req = msg.get("req")
    if not isinstance(req, int) or isinstance(req, bool):
        req = None
    return msg, req, None


def process_request(db: Database, terminal_id: str, payload: bytes) -> dict:
    """Card check. Deliberately free of MQTT so it can be tested directly."""
    msg, req, err = _decode(payload)
    if err:
        return CardResult("error", reason=err).to_message(None)
    uid = msg.get("uid")
    if not isinstance(uid, str):
        return CardResult("error", reason="invalid_uid").to_message(req)
    return db.handle_card(terminal_id, uid).to_message(req)


def process_session_request(db: Database, terminal_id: str, payload: bytes) -> dict:
    """Logout from the menu. Only for people logged in at this terminal."""
    msg, req, err = _decode(payload)
    if err:
        return {"req": None, "result": "error", "reason": err}
    if msg.get("action") != "logout":
        return {"req": req, "result": "error", "reason": "unknown_action"}
    emp = msg.get("employee")
    if not isinstance(emp, int) or isinstance(emp, bool):
        return {"req": req, "result": "error", "reason": "invalid_employee"}
    if not db.logout(emp, terminal_id=terminal_id, reason="menu"):
        return {"req": req, "result": "error", "reason": "not_logged_in_here"}
    return {"req": req, "result": "ok"}


def auto_logout_due(now: datetime, at: time | None, last_run: date | None) -> bool:
    return at is not None and now.time() >= at and last_run != now.date()


class RfidService:
    def __init__(self, cfg: config_mod.Config):
        self.cfg = cfg
        self.db = Database(cfg.db_path, cfg.pepper)
        self.inbox: queue.Queue[tuple[str, bytes]] = queue.Queue()
        self.stop_event = threading.Event()
        self.presence_dirty = threading.Event()  # resend after (re)connecting
        self.last_presence: str | None = None

        # If the service starts after the logout time, don't log everyone out
        # right away but on the next evening.
        now = datetime.now()
        at = cfg.auto_logout
        self.last_auto_logout: date | None = now.date() if at and now.time() >= at else None

        self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="sht-rfid-service")
        self.client.username_pw_set(cfg.mqtt_username, cfg.mqtt_password)
        self.client.reconnect_delay_set(min_delay=1, max_delay=30)
        self.client.on_connect = self._on_connect
        self.client.on_disconnect = self._on_disconnect
        self.client.on_message = self._on_message

    # ---------- paho thread: only receive ----------

    def _on_connect(self, client, userdata, flags, reason_code, properties):
        if reason_code.is_failure:
            log.error("MQTT connection refused: %s", reason_code)
            return
        log.info("Connected to broker %s:%d", self.cfg.mqtt_host, self.cfg.mqtt_port)
        client.subscribe(REQUEST_TOPIC, qos=1)
        self.presence_dirty.set()

    def _on_disconnect(self, client, userdata, flags, reason_code, properties):
        if reason_code != 0:
            log.warning("Lost connection to broker (%s), reconnecting ...", reason_code)

    def _on_message(self, client, userdata, message):
        self.inbox.put((message.topic, message.payload))

    # ---------- main thread ----------

    def _handle(self, topic: str, payload: bytes) -> None:
        parsed = parse_topic(topic)
        if parsed is None:
            return
        terminal_id, kind = parsed
        try:
            if kind == "rfid":
                answer = process_request(self.db, terminal_id, payload)
            else:
                answer = process_session_request(self.db, terminal_id, payload)
        except Exception:
            log.exception("Error handling request from %s", terminal_id)
            answer = {"req": None, "result": "error", "reason": "internal_error"}

        # The UID is never logged.
        detail = answer.get("name") or answer.get("reason", "")
        if answer.get("session"):
            detail += f" ({answer['session']})"
        log.info("%s %s: %s %s", terminal_id, kind, answer["result"], detail)
        self.client.publish(response_topic(terminal_id, kind), json.dumps(answer), qos=1)
        self._publish_presence()

    def _publish_presence(self, force: bool = False) -> None:
        payload = json.dumps({"people": self.db.presence()}, separators=(",", ":"))
        if force or payload != self.last_presence:
            # retained: a terminal gets the list as soon as it subscribes.
            self.client.publish(PRESENCE_TOPIC, payload, qos=1, retain=True)
            self.last_presence = payload

    def _check_auto_logout(self) -> None:
        now = datetime.now()
        if auto_logout_due(now, self.cfg.auto_logout, self.last_auto_logout):
            self.last_auto_logout = now.date()
            n = self.db.logout_all(reason="auto_logout")
            log.info("Evening logout: %d person(s) logged out", n)
            self._publish_presence()

    def run(self) -> None:
        def stop(signum, frame):
            log.info("Shutting down ...")
            self.stop_event.set()

        signal.signal(signal.SIGTERM, stop)
        signal.signal(signal.SIGINT, stop)

        # connect_async: if the broker is not up yet, paho keeps connecting in
        # the background instead of failing with an exception.
        self.client.connect_async(self.cfg.mqtt_host, self.cfg.mqtt_port, keepalive=30)
        self.client.loop_start()
        try:
            while not self.stop_event.is_set():
                try:
                    topic, payload = self.inbox.get(timeout=1.0)
                    self._handle(topic, payload)
                except queue.Empty:
                    pass
                # This also delivers changes made with sht-admin (another
                # process) within 1 s. Only sent when something changed.
                force = self.presence_dirty.is_set()
                self.presence_dirty.clear()
                self._publish_presence(force=force)
                self._check_auto_logout()
        finally:
            self.client.disconnect()
            self.client.loop_stop()
            self.db.close()


def main() -> None:
    parser = argparse.ArgumentParser(description="RFID service of the Smart Home Terminal")
    parser.add_argument("--config", help="path to the TOML configuration")
    args = parser.parse_args()

    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    RfidService(config_mod.load(args.config)).run()


if __name__ == "__main__":
    main()
