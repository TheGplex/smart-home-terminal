"""Admin command line for employees, cards, terminals and sessions.

Examples:
  python -m rfid_service.manage employee add Gabriel Bolena --role admin
  python -m rfid_service.manage terminal add terminal1 "Entrance" --location "Room 214"
  python -m rfid_service.manage enroll --employee 1 --terminal terminal1
  python -m rfid_service.manage log
"""

from __future__ import annotations

import argparse
import sqlite3
import sys
from datetime import datetime

from . import config as config_mod
from .db import Database


def _yes_no(v: int) -> str:
    return "yes" if v else "no"


def _local(ts: str) -> str:
    return datetime.fromisoformat(ts).astimezone().strftime("%Y-%m-%d %H:%M:%S")


def cmd_employee(db: Database, a: argparse.Namespace) -> None:
    if a.action == "add":
        emp_id = db.add_employee(a.first_name, a.last_name, a.role)
        print(f"Employee {emp_id} added: {a.first_name} {a.last_name} ({a.role})")
    elif a.action == "list":
        print(f"{'ID':>3}  {'Name':<28} {'Role':<6} {'Active':<6} Cards")
        for e in db.list_employees():
            name = f"{e['first_name']} {e['last_name']}"
            print(f"{e['id']:>3}  {name:<28} {e['role']:<6} {_yes_no(e['active']):<6} {e['cards']}")
    else:
        ok = db.set_employee_active(a.id, a.action == "enable")
        print("OK" if ok else f"Employee {a.id} not found", file=sys.stdout if ok else sys.stderr)


def cmd_card(db: Database, a: argparse.Namespace) -> None:
    if a.action == "list":
        print(f"{'ID':>3}  {'Employee':<28} {'Label':<14} Active")
        for c in db.list_cards(a.employee):
            name = f"{c['first_name']} {c['last_name']} ({c['employee_id']})"
            print(f"{c['id']:>3}  {name:<28} {c['label'] or '-':<14} {_yes_no(c['active'])}")
    else:
        ok = db.set_card_active(a.id, a.action == "unblock")
        print("OK" if ok else f"Card {a.id} not found", file=sys.stdout if ok else sys.stderr)


def cmd_terminal(db: Database, a: argparse.Namespace) -> None:
    if a.action == "add":
        db.add_terminal(a.id, a.name, a.location)
        print(f"Terminal {a.id} added. Remember to create the MQTT user {a.id} in Mosquitto.")
    elif a.action == "list":
        print(f"{'ID':<12} {'Name':<20} {'Location':<20} Active")
        for t in db.list_terminals():
            print(f"{t['id']:<12} {t['name']:<20} {t['location'] or '-':<20} {_yes_no(t['active'])}")
    else:
        ok = db.set_terminal_active(a.id, a.action == "enable")
        print("OK" if ok else f"Terminal {a.id} not found", file=sys.stdout if ok else sys.stderr)


def cmd_enroll(db: Database, a: argparse.Namespace) -> None:
    expires = db.start_enrollment(a.terminal, a.employee, a.label, a.ttl)
    print(
        f"Present the card at {a.terminal} before {expires.astimezone().strftime('%H:%M:%S')}. "
        f"Check the result with 'log'."
    )


def cmd_session(db: Database, a: argparse.Namespace) -> None:
    if a.action == "list":
        rows = db.list_sessions()
        if not rows:
            print("Nobody is logged in.")
        for r in rows:
            print(f"{r['terminal_id']:<12} {r['first_name']} {r['last_name']} ({r['employee_id']}), since {_local(r['since'])}")
    elif a.all:
        print(f"{db.logout_all(reason='admin')} person(s) logged out.")
    elif a.employee is not None:
        ok = db.logout(a.employee, reason="admin")
        print("OK" if ok else f"Employee {a.employee} is not logged in",
              file=sys.stdout if ok else sys.stderr)
    else:
        print("Give an employee ID or --all", file=sys.stderr)


def cmd_log(db: Database, a: argparse.Namespace) -> None:
    for r in reversed(db.recent_log(a.limit)):
        who = f"{r['first_name']} {r['last_name']}" if r["first_name"] else "-"
        print(f"{_local(r['ts'])}  {r['terminal_id']:<10} {r['result']:<9} {who:<24} {r['reason'] or ''}")


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="Manage the RFID database")
    p.add_argument("--config", help="path to the TOML configuration")
    sub = p.add_subparsers(dest="command", required=True)

    emp = sub.add_parser("employee", help="manage employees")
    emp_sub = emp.add_subparsers(dest="action", required=True)
    e_add = emp_sub.add_parser("add")
    e_add.add_argument("first_name")
    e_add.add_argument("last_name")
    e_add.add_argument("--role", choices=["user", "admin"], default="user")
    emp_sub.add_parser("list")
    for action in ("enable", "disable"):
        emp_sub.add_parser(action).add_argument("id", type=int)
    emp.set_defaults(func=cmd_employee)

    card = sub.add_parser("card", help="manage cards")
    card_sub = card.add_subparsers(dest="action", required=True)
    card_sub.add_parser("list").add_argument("--employee", type=int)
    for action in ("block", "unblock"):
        card_sub.add_parser(action).add_argument("id", type=int)
    card.set_defaults(func=cmd_card)

    term = sub.add_parser("terminal", help="manage terminals")
    term_sub = term.add_subparsers(dest="action", required=True)
    t_add = term_sub.add_parser("add")
    t_add.add_argument("id", help="equals the MQTT user name, e.g. terminal1")
    t_add.add_argument("name")
    t_add.add_argument("--location")
    term_sub.add_parser("list")
    for action in ("enable", "disable"):
        term_sub.add_parser(action).add_argument("id")
    term.set_defaults(func=cmd_terminal)

    enr = sub.add_parser("enroll", help="assign the next card presented at a terminal to an employee")
    enr.add_argument("--employee", type=int, required=True)
    enr.add_argument("--terminal", required=True)
    enr.add_argument("--label", help="e.g. 'key fob'")
    enr.add_argument("--ttl", type=int, default=60, help="seconds, default 60")
    enr.set_defaults(func=cmd_enroll)

    ses = sub.add_parser("session", help="show or end logins")
    ses_sub = ses.add_subparsers(dest="action", required=True)
    ses_sub.add_parser("list")
    s_out = ses_sub.add_parser("logout")
    s_out.add_argument("employee", type=int, nargs="?")
    s_out.add_argument("--all", action="store_true", help="log out everyone")
    ses.set_defaults(func=cmd_session)

    lg = sub.add_parser("log", help="show recent access attempts")
    lg.add_argument("--limit", type=int, default=20)
    lg.set_defaults(func=cmd_log)
    return p


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    cfg = config_mod.load(args.config)
    db = Database(cfg.db_path, cfg.pepper)
    try:
        args.func(db, args)
    except sqlite3.IntegrityError as e:
        print(f"Rejected: {e}", file=sys.stderr)
        return 1
    finally:
        db.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
