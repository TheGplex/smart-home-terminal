"""Datenbankschicht für die RFID-Zugangsprüfung.

Die Kernfunktion ist handle_card(): Sie bekommt Terminal-ID und UID und
entscheidet über Zutritt oder Anlernen. Jede Entscheidung landet im access_log.
"""

from __future__ import annotations

import hashlib
import hmac
import re
import sqlite3
from dataclasses import dataclass
from datetime import datetime, timedelta, timezone
from pathlib import Path

SCHEMA_FILE = Path(__file__).with_name("schema.sql")

# 4, 7 oder 10 Byte UID -> 8 bis 20 Hex-Zeichen
_UID_RE = re.compile(r"^(?:[0-9A-F]{2}){4,10}$")

ENROLL_TTL_SECONDS = 60


@dataclass(frozen=True)
class CardResult:
    result: str  # granted | denied | enrolled | error
    name: str | None = None
    role: str | None = None
    reason: str | None = None
    session: str | None = None  # bei granted: login | logout

    def to_message(self, req: int | None) -> dict:
        msg: dict = {"req": req, "result": self.result}
        if self.name is not None:
            msg["name"] = self.name
            msg["role"] = self.role
        if self.session is not None:
            msg["session"] = self.session
        if self.reason is not None:
            msg["reason"] = self.reason
        return msg


def _now() -> datetime:
    return datetime.now(timezone.utc)


def _iso(ts: datetime) -> str:
    return ts.astimezone(timezone.utc).isoformat(timespec="seconds")


def display_name(first: str, last: str) -> str:
    """Kurzname fürs Display, z. B. 'Gabriel B.'"""
    return f"{first} {last[:1]}." if last else first


def normalize_uid(uid: str) -> str:
    uid = uid.strip().upper().replace(":", "").replace(" ", "")
    if not _UID_RE.match(uid):
        raise ValueError("ungueltige UID")
    return uid


class Database:
    def __init__(self, path: str | Path, pepper: bytes):
        if len(pepper) < 16:
            raise ValueError("Pepper muss mindestens 16 Byte lang sein")
        self._pepper = pepper
        self.conn = sqlite3.connect(str(path))
        self.conn.row_factory = sqlite3.Row
        self.conn.execute("PRAGMA foreign_keys = ON")
        self.conn.execute("PRAGMA journal_mode = WAL")
        self.conn.executescript(SCHEMA_FILE.read_text(encoding="utf-8"))

    def close(self) -> None:
        self.conn.close()

    # ---------- Hashing ----------

    def hash_uid(self, uid: str) -> str:
        raw = bytes.fromhex(normalize_uid(uid))
        return hmac.new(self._pepper, raw, hashlib.sha256).hexdigest()

    # ---------- Mitarbeiter ----------

    def add_employee(self, first_name: str, last_name: str, role: str = "user") -> int:
        with self.conn:
            cur = self.conn.execute(
                "INSERT INTO employees (first_name, last_name, role, created_at) VALUES (?, ?, ?, ?)",
                (first_name, last_name, role, _iso(_now())),
            )
        return cur.lastrowid

    def list_employees(self) -> list[sqlite3.Row]:
        return self.conn.execute(
            """SELECT e.*, COUNT(c.id) AS cards
               FROM employees e LEFT JOIN cards c ON c.employee_id = e.id AND c.active = 1
               GROUP BY e.id ORDER BY e.last_name, e.first_name"""
        ).fetchall()

    def set_employee_active(self, employee_id: int, active: bool) -> bool:
        with self.conn:
            cur = self.conn.execute(
                "UPDATE employees SET active = ? WHERE id = ?", (int(active), employee_id)
            )
            if not active:
                self.conn.execute("DELETE FROM sessions WHERE employee_id = ?", (employee_id,))
        return cur.rowcount == 1

    # ---------- Karten ----------

    def list_cards(self, employee_id: int | None = None) -> list[sqlite3.Row]:
        sql = """SELECT c.id, c.employee_id, c.label, c.active, c.created_at,
                        e.first_name, e.last_name
                 FROM cards c JOIN employees e ON e.id = c.employee_id"""
        args: tuple = ()
        if employee_id is not None:
            sql += " WHERE c.employee_id = ?"
            args = (employee_id,)
        return self.conn.execute(sql + " ORDER BY c.id", args).fetchall()

    def set_card_active(self, card_id: int, active: bool) -> bool:
        with self.conn:
            cur = self.conn.execute("UPDATE cards SET active = ? WHERE id = ?", (int(active), card_id))
        return cur.rowcount == 1

    # ---------- Terminals ----------

    def add_terminal(self, terminal_id: str, name: str, location: str | None = None) -> None:
        with self.conn:
            self.conn.execute(
                "INSERT INTO terminals (id, name, location, created_at) VALUES (?, ?, ?, ?)",
                (terminal_id, name, location, _iso(_now())),
            )

    def list_terminals(self) -> list[sqlite3.Row]:
        return self.conn.execute("SELECT * FROM terminals ORDER BY id").fetchall()

    def set_terminal_active(self, terminal_id: str, active: bool) -> bool:
        with self.conn:
            cur = self.conn.execute(
                "UPDATE terminals SET active = ? WHERE id = ?", (int(active), terminal_id)
            )
            if not active:
                self.conn.execute("DELETE FROM sessions WHERE terminal_id = ?", (terminal_id,))
        return cur.rowcount == 1

    # ---------- Sitzungen ----------

    def presence(self) -> list[dict]:
        """Alle aktiven Mitarbeiter mit Anmeldestatus, sortiert nach Name."""
        rows = self.conn.execute(
            """SELECT e.id, e.first_name, e.last_name, s.terminal_id, t.name AS place
               FROM employees e
               LEFT JOIN sessions s ON s.employee_id = e.id
               LEFT JOIN terminals t ON t.id = s.terminal_id
               WHERE e.active = 1
               ORDER BY e.first_name, e.last_name"""
        ).fetchall()
        people = []
        for r in rows:
            p = {"id": r["id"], "name": display_name(r["first_name"], r["last_name"]),
                 "online": r["terminal_id"] is not None}
            if p["online"]:
                p["terminal"] = r["terminal_id"]
                p["place"] = r["place"]
            people.append(p)
        return people

    def list_sessions(self) -> list[sqlite3.Row]:
        return self.conn.execute(
            """SELECT s.employee_id, e.first_name, e.last_name, s.terminal_id, s.since
               FROM sessions s JOIN employees e ON e.id = s.employee_id
               ORDER BY s.terminal_id, e.first_name"""
        ).fetchall()

    def logout(self, employee_id: int, terminal_id: str | None = None,
               reason: str = "menu", now: datetime | None = None) -> bool:
        """Meldet eine Person ab. Mit terminal_id nur, wenn sie dort angemeldet ist."""
        ts = _iso(now or _now())
        sql = "DELETE FROM sessions WHERE employee_id = ?"
        args: tuple = (employee_id,)
        if terminal_id is not None:
            sql += " AND terminal_id = ?"
            args = (employee_id, terminal_id)
        with self.conn:
            row = self.conn.execute(
                "SELECT terminal_id FROM sessions WHERE employee_id = ?", (employee_id,)
            ).fetchone()
            cur = self.conn.execute(sql, args)
            if cur.rowcount == 1:
                self._log(ts, row["terminal_id"], None, CardResult("logout", reason=reason),
                          employee_id=employee_id)
        return cur.rowcount == 1

    def logout_all(self, reason: str = "auto_logout", now: datetime | None = None) -> int:
        ts = _iso(now or _now())
        with self.conn:
            rows = self.conn.execute("SELECT employee_id, terminal_id FROM sessions").fetchall()
            for r in rows:
                self._log(ts, r["terminal_id"], None, CardResult("logout", reason=reason),
                          employee_id=r["employee_id"])
            self.conn.execute("DELETE FROM sessions")
        return len(rows)

    # ---------- Anlernen ----------

    def start_enrollment(
        self,
        terminal_id: str,
        employee_id: int,
        label: str | None = None,
        ttl: int = ENROLL_TTL_SECONDS,
        now: datetime | None = None,
    ) -> datetime:
        now = now or _now()
        expires = now + timedelta(seconds=ttl)
        with self.conn:
            self.conn.execute(
                """INSERT INTO pending_enrollments (terminal_id, employee_id, label, expires_at)
                   VALUES (?, ?, ?, ?)
                   ON CONFLICT(terminal_id) DO UPDATE SET
                       employee_id = excluded.employee_id,
                       label = excluded.label,
                       expires_at = excluded.expires_at""",
                (terminal_id, employee_id, label, _iso(expires)),
            )
        return expires

    # ---------- Log ----------

    def recent_log(self, limit: int = 20) -> list[sqlite3.Row]:
        return self.conn.execute(
            """SELECT l.ts, l.terminal_id, l.result, l.reason, e.first_name, e.last_name
               FROM access_log l LEFT JOIN employees e ON e.id = l.employee_id
               ORDER BY l.id DESC LIMIT ?""",
            (limit,),
        ).fetchall()

    def _log(self, ts: str, terminal_id: str, uid_hash: str | None, res: CardResult,
             card_id: int | None = None, employee_id: int | None = None) -> None:
        self.conn.execute(
            """INSERT INTO access_log (ts, terminal_id, uid_hash, card_id, employee_id, result, reason)
               VALUES (?, ?, ?, ?, ?, ?, ?)""",
            (ts, terminal_id, uid_hash, card_id, employee_id, res.result, res.reason or res.session),
        )

    # ---------- Kernlogik ----------

    def handle_card(self, terminal_id: str, uid: str, now: datetime | None = None) -> CardResult:
        now = now or _now()
        ts = _iso(now)

        with self.conn:  # eine Transaktion: Entscheidung und Log gemeinsam
            terminal = self.conn.execute(
                "SELECT active FROM terminals WHERE id = ?", (terminal_id,)
            ).fetchone()
            if terminal is None or not terminal["active"]:
                res = CardResult("error", reason="terminal_not_allowed")
                self._log(ts, terminal_id, None, res)
                return res

            try:
                uid_hash = self.hash_uid(uid)
            except ValueError:
                res = CardResult("error", reason="invalid_uid")
                self._log(ts, terminal_id, None, res)
                return res

            pending = self.conn.execute(
                "SELECT * FROM pending_enrollments WHERE terminal_id = ?", (terminal_id,)
            ).fetchone()
            if pending is not None:
                self.conn.execute(
                    "DELETE FROM pending_enrollments WHERE terminal_id = ?", (terminal_id,)
                )
                if pending["expires_at"] >= ts:
                    return self._enroll(ts, terminal_id, uid_hash, pending)

            return self._verify(ts, terminal_id, uid_hash)

    def _enroll(self, ts: str, terminal_id: str, uid_hash: str, pending: sqlite3.Row) -> CardResult:
        existing = self.conn.execute(
            "SELECT id, employee_id FROM cards WHERE uid_hash = ?", (uid_hash,)
        ).fetchone()
        if existing is not None:
            res = CardResult("denied", reason="card_already_assigned")
            self._log(ts, terminal_id, uid_hash, res, existing["id"], existing["employee_id"])
            return res

        emp = self.conn.execute(
            "SELECT * FROM employees WHERE id = ?", (pending["employee_id"],)
        ).fetchone()
        cur = self.conn.execute(
            "INSERT INTO cards (employee_id, uid_hash, label, created_at) VALUES (?, ?, ?, ?)",
            (emp["id"], uid_hash, pending["label"], ts),
        )
        res = CardResult(
            "enrolled", display_name(emp["first_name"], emp["last_name"]), emp["role"]
        )
        self._log(ts, terminal_id, uid_hash, res, cur.lastrowid, emp["id"])
        return res

    def _verify(self, ts: str, terminal_id: str, uid_hash: str) -> CardResult:
        row = self.conn.execute(
            """SELECT c.id AS card_id, c.active AS card_active,
                      e.id AS employee_id, e.active AS employee_active,
                      e.first_name, e.last_name, e.role
               FROM cards c JOIN employees e ON e.id = c.employee_id
               WHERE c.uid_hash = ?""",
            (uid_hash,),
        ).fetchone()

        if row is None:
            res = CardResult("denied", reason="unknown_card")
            self._log(ts, terminal_id, uid_hash, res)
            return res
        if not row["card_active"]:
            res = CardResult("denied", reason="card_blocked")
        elif not row["employee_active"]:
            res = CardResult("denied", reason="employee_inactive")
        else:
            # Karte am selben Terminal erneut auflegen = abmelden. An einem
            # anderen Terminal auflegen = dort anmelden (und hier abmelden).
            current = self.conn.execute(
                "SELECT terminal_id FROM sessions WHERE employee_id = ?", (row["employee_id"],)
            ).fetchone()
            if current is not None and current["terminal_id"] == terminal_id:
                self.conn.execute("DELETE FROM sessions WHERE employee_id = ?", (row["employee_id"],))
                session = "logout"
            else:
                self.conn.execute(
                    """INSERT INTO sessions (employee_id, terminal_id, since) VALUES (?, ?, ?)
                       ON CONFLICT(employee_id) DO UPDATE SET
                           terminal_id = excluded.terminal_id, since = excluded.since""",
                    (row["employee_id"], terminal_id, ts),
                )
                session = "login"
            res = CardResult(
                "granted", display_name(row["first_name"], row["last_name"]), row["role"],
                session=session,
            )
        self._log(ts, terminal_id, uid_hash, res, row["card_id"], row["employee_id"])
        return res
