from datetime import datetime, timedelta, timezone

import pytest

from rfid_service.db import Database, display_name, normalize_uid

PEPPER = b"0123456789abcdef0123456789abcdef"
UID_A = "04A1B2C3D4E5F6"
UID_B = "DEADBEEF"


@pytest.fixture
def db(tmp_path):
    d = Database(tmp_path / "test.db", PEPPER)
    d.add_terminal("terminal1", "Eingang")
    yield d
    d.close()


def enroll(db, uid, first="Gabriel", last="Bolena", role="user", terminal="terminal1"):
    emp = db.add_employee(first, last, role)
    db.start_enrollment(terminal, emp)
    res = db.handle_card(terminal, uid)
    assert res.result == "enrolled"
    return emp


def test_normalize_uid_accepts_common_formats():
    assert normalize_uid("04:a1:b2:c3") == "04A1B2C3"
    assert normalize_uid(" deadbeef ") == "DEADBEEF"


@pytest.mark.parametrize("bad", ["", "123", "XYZ12345", "0102030", "00" * 11])
def test_normalize_uid_rejects_invalid(bad):
    with pytest.raises(ValueError):
        normalize_uid(bad)


def test_hash_depends_on_pepper_and_never_contains_uid(tmp_path):
    other = Database(tmp_path / "other.db", b"another-pepper-of-32-bytes-long!")
    d = Database(tmp_path / "a.db", PEPPER)
    h = d.hash_uid(UID_A)
    assert h != other.hash_uid(UID_A)
    assert h == d.hash_uid(UID_A.lower())
    assert UID_A.lower() not in h


def test_unknown_card_is_denied_and_logged(db):
    res = db.handle_card("terminal1", UID_A)
    assert (res.result, res.reason) == ("denied", "unknown_card")
    log = db.recent_log()
    assert log[0]["result"] == "denied"


def test_enrolled_card_is_granted(db):
    enroll(db, UID_A, role="admin")
    res = db.handle_card("terminal1", UID_A)
    assert res.result == "granted"
    assert res.name == "Gabriel B."
    assert res.role == "admin"


def test_uid_is_not_stored_in_plain_text(db):
    enroll(db, UID_A)
    dump = "\n".join(db.conn.iterdump())
    assert UID_A not in dump.upper()


def test_blocked_card_and_inactive_employee_are_denied(db):
    emp = enroll(db, UID_A)
    card_id = db.list_cards(emp)[0]["id"]

    db.set_card_active(card_id, False)
    assert db.handle_card("terminal1", UID_A).reason == "card_blocked"

    db.set_card_active(card_id, True)
    db.set_employee_active(emp, False)
    assert db.handle_card("terminal1", UID_A).reason == "employee_inactive"


def test_unknown_or_inactive_terminal_is_rejected(db):
    enroll(db, UID_A)
    assert db.handle_card("terminal9", UID_A).reason == "terminal_not_allowed"
    db.set_terminal_active("terminal1", False)
    assert db.handle_card("terminal1", UID_A).reason == "terminal_not_allowed"


def test_invalid_uid_is_an_error(db):
    assert db.handle_card("terminal1", "nonsense").reason == "invalid_uid"


def test_enrollment_expires(db):
    emp = db.add_employee("Reinhard", "Daxboeck")
    start = datetime(2026, 12, 4, 9, 0, tzinfo=timezone.utc)
    db.start_enrollment("terminal1", emp, now=start, ttl=60)
    res = db.handle_card("terminal1", UID_B, now=start + timedelta(seconds=61))
    assert (res.result, res.reason) == ("denied", "unknown_card")


def test_enrollment_is_used_only_once(db):
    enroll(db, UID_A)
    # a second card without a new pending enrollment is not enrolled
    assert db.handle_card("terminal1", UID_B).reason == "unknown_card"


def test_enrollment_only_applies_to_its_terminal(db):
    db.add_terminal("terminal2", "Buero")
    emp = db.add_employee("Reinhard", "Daxboeck")
    db.start_enrollment("terminal1", emp)
    assert db.handle_card("terminal2", UID_B).reason == "unknown_card"
    assert db.handle_card("terminal1", UID_B).result == "enrolled"


def test_card_cannot_be_assigned_twice(db):
    enroll(db, UID_A)
    other = db.add_employee("Reinhard", "Daxboeck")
    db.start_enrollment("terminal1", other)
    res = db.handle_card("terminal1", UID_A)
    assert (res.result, res.reason) == ("denied", "card_already_assigned")
    assert len(db.list_cards(other)) == 0


def test_employee_with_several_cards(db):
    emp = enroll(db, UID_A)
    db.start_enrollment("terminal1", emp, label="Ersatz")
    assert db.handle_card("terminal1", UID_B).result == "enrolled"
    assert len(db.list_cards(emp)) == 2
    assert db.handle_card("terminal1", UID_B).result == "granted"


def test_display_name():
    assert display_name("Gabriel", "Bolena") == "Gabriel B."
    assert display_name("Gabriel", "") == "Gabriel"


def test_response_message_format(db):
    enroll(db, UID_A)
    msg = db.handle_card("terminal1", UID_A).to_message(17)
    assert msg == {"req": 17, "result": "granted", "name": "Gabriel B.", "role": "user",
                   "session": "login"}
    msg = db.handle_card("terminal1", UID_B).to_message(18)
    assert msg == {"req": 18, "result": "denied", "reason": "unknown_card"}


# ---------- Sessions ----------

def test_card_toggles_login_and_logout(db):
    enroll(db, UID_A)
    assert db.handle_card("terminal1", UID_A).session == "login"
    assert db.presence()[0]["online"] is True
    assert db.handle_card("terminal1", UID_A).session == "logout"
    assert db.presence()[0]["online"] is False
    assert db.handle_card("terminal1", UID_A).session == "login"


def test_login_elsewhere_moves_the_session(db):
    db.add_terminal("terminal2", "Buero")
    enroll(db, UID_A)
    db.handle_card("terminal1", UID_A)
    res = db.handle_card("terminal2", UID_A)
    assert res.session == "login"
    p = db.presence()[0]
    assert (p["terminal"], p["place"]) == ("terminal2", "Buero")
    assert len(db.list_sessions()) == 1


def test_several_people_on_one_terminal(db):
    enroll(db, UID_A)
    enroll(db, UID_B, first="Reinhard", last="Daxboeck")
    db.handle_card("terminal1", UID_A)
    db.handle_card("terminal1", UID_B)
    assert [p["online"] for p in db.presence()] == [True, True]
    assert {s["terminal_id"] for s in db.list_sessions()} == {"terminal1"}


def test_presence_lists_offline_people_and_hides_inactive(db):
    emp = enroll(db, UID_A)
    other = db.add_employee("Mia", "Klein")
    db.handle_card("terminal1", UID_A)
    names = {p["name"]: p for p in db.presence()}
    assert names["Gabriel B."]["online"] and names["Gabriel B."]["place"] == "Eingang"
    assert names["Mia K."] == {"id": other, "name": "Mia K.", "online": False}
    db.set_employee_active(emp, False)
    assert [p["name"] for p in db.presence()] == ["Mia K."]
    assert db.list_sessions() == []


def test_menu_logout_only_for_people_at_that_terminal(db):
    db.add_terminal("terminal2", "Buero")
    emp = enroll(db, UID_A)
    db.handle_card("terminal1", UID_A)
    assert db.logout(emp, terminal_id="terminal2") is False
    assert db.logout(emp, terminal_id="terminal1") is True
    assert db.logout(emp, terminal_id="terminal1") is False
    assert db.recent_log(1)[0]["result"] == "logout"


def test_logout_all_and_terminal_disable(db):
    enroll(db, UID_A)
    enroll(db, UID_B, first="Reinhard", last="Daxboeck")
    db.handle_card("terminal1", UID_A)
    db.handle_card("terminal1", UID_B)
    assert db.logout_all() == 2
    assert all(not p["online"] for p in db.presence())
    db.handle_card("terminal1", UID_A)
    db.set_terminal_active("terminal1", False)
    assert db.list_sessions() == []


def test_enrollment_does_not_log_in(db):
    enroll(db, UID_A)
    assert db.presence()[0]["online"] is False


def test_denied_card_does_not_change_sessions(db):
    emp = enroll(db, UID_A)
    db.handle_card("terminal1", UID_A)
    card_id = db.list_cards(emp)[0]["id"]
    db.set_card_active(card_id, False)
    assert db.handle_card("terminal1", UID_A).result == "denied"
    assert db.presence()[0]["online"] is True
