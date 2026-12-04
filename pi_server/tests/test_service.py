import json

import pytest

from rfid_service.db import Database
from datetime import date, datetime, time

from rfid_service.service import (
    auto_logout_due,
    parse_topic,
    process_request,
    process_session_request,
)

PEPPER = b"0123456789abcdef0123456789abcdef"


@pytest.fixture
def db(tmp_path):
    d = Database(tmp_path / "test.db", PEPPER)
    d.add_terminal("terminal1", "Eingang")
    emp = d.add_employee("Gabriel", "Bolena", "admin")
    d.start_enrollment("terminal1", emp)
    d.handle_card("terminal1", "DEADBEEF")
    yield d
    d.close()


def ask(db, payload, terminal="terminal1"):
    if not isinstance(payload, bytes):
        payload = json.dumps(payload).encode()
    return process_request(db, terminal, payload)


@pytest.mark.parametrize(
    "topic, expected",
    [
        ("sht/terminal/terminal1/rfid/request", ("terminal1", "rfid")),
        ("sht/terminal/terminal1/session/request", ("terminal1", "session")),
        ("sht/terminal//rfid/request", None),
        ("sht/terminal/terminal1/rfid/response", None),
        ("sht/terminal/terminal1/other/request", None),
        ("sht/terminal/a/b/rfid/request", None),
        ("other/terminal/terminal1/rfid/request", None),
    ],
)
def test_parse_topic(topic, expected):
    assert parse_topic(topic) == expected


def test_granted_request_echoes_req(db):
    assert ask(db, {"req": 5, "uid": "DEADBEEF"}) == {
        "req": 5, "result": "granted", "name": "Gabriel B.", "role": "admin", "session": "login"
    }


def test_denied_request(db):
    assert ask(db, {"req": 6, "uid": "01020304"}) == {
        "req": 6, "result": "denied", "reason": "unknown_card"
    }


@pytest.mark.parametrize(
    "payload, reason",
    [
        (b"not json", "invalid_json"),
        (b"\xff\xfe", "invalid_json"),
        (b"[1, 2]", "invalid_json"),
        ({"req": 1}, "invalid_uid"),
        ({"req": 1, "uid": 1234}, "invalid_uid"),
        ({"req": 1, "uid": "zz"}, "invalid_uid"),
        (b"{" + b" " * 300 + b"}", "payload_too_large"),
    ],
)
def test_invalid_requests(db, payload, reason):
    answer = ask(db, payload)
    assert answer["result"] == "error"
    assert answer["reason"] == reason


def test_non_integer_req_is_dropped(db):
    assert ask(db, {"req": "x", "uid": "DEADBEEF"})["req"] is None
    assert ask(db, {"req": True, "uid": "DEADBEEF"})["req"] is None


# ---------- Sitzungen ----------

def session(db, payload, terminal="terminal1"):
    return process_session_request(db, terminal, json.dumps(payload).encode())


def test_menu_logout(db):
    ask(db, {"req": 1, "uid": "DEADBEEF"})  # anmelden
    assert db.presence()[0]["online"]
    assert session(db, {"req": 2, "action": "logout", "employee": 1}) == {"req": 2, "result": "ok"}
    assert not db.presence()[0]["online"]
    assert session(db, {"req": 3, "action": "logout", "employee": 1})["reason"] == "not_logged_in_here"


def test_menu_logout_from_other_terminal_is_refused(db):
    db.add_terminal("terminal2", "Buero")
    ask(db, {"req": 1, "uid": "DEADBEEF"})
    answer = session(db, {"req": 2, "action": "logout", "employee": 1}, terminal="terminal2")
    assert answer["reason"] == "not_logged_in_here"
    assert db.presence()[0]["online"]


@pytest.mark.parametrize(
    "payload, reason",
    [
        ({"req": 1, "action": "dance", "employee": 1}, "unknown_action"),
        ({"req": 1, "action": "logout"}, "invalid_employee"),
        ({"req": 1, "action": "logout", "employee": "1"}, "invalid_employee"),
        ({"req": 1, "action": "logout", "employee": True}, "invalid_employee"),
    ],
)
def test_invalid_session_requests(db, payload, reason):
    answer = session(db, payload)
    assert (answer["result"], answer["reason"]) == ("error", reason)


def test_session_request_with_broken_json(db):
    assert process_session_request(db, "terminal1", b"kaputt")["reason"] == "invalid_json"


def test_auto_logout_due():
    at = time(22, 0)
    evening = datetime(2026, 12, 4, 22, 0, 30)
    assert auto_logout_due(evening, at, None)
    assert auto_logout_due(evening, at, date(2026, 12, 3))
    assert not auto_logout_due(evening, at, date(2026, 12, 4))          # heute schon
    assert not auto_logout_due(datetime(2026, 12, 4, 21, 59), at, None)  # noch zu früh
    assert not auto_logout_due(evening, None, None)                      # abgeschaltet
