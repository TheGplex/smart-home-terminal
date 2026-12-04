import json

import pytest

from rfid_service.db import Database
from rfid_service.service import process_request, terminal_from_topic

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
        ("sht/terminal/terminal1/rfid/request", "terminal1"),
        ("sht/terminal//rfid/request", None),
        ("sht/terminal/terminal1/rfid/response", None),
        ("sht/terminal/a/b/rfid/request", None),
        ("other/terminal/terminal1/rfid/request", None),
    ],
)
def test_terminal_from_topic(topic, expected):
    assert terminal_from_topic(topic) == expected


def test_granted_request_echoes_req(db):
    assert ask(db, {"req": 5, "uid": "DEADBEEF"}) == {
        "req": 5, "result": "granted", "name": "Gabriel B.", "role": "admin"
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
