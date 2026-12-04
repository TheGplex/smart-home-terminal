-- Central database for RFID access control (SQLite)
-- Timestamps: UTC in ISO 8601 format

PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS employees (
    id          INTEGER PRIMARY KEY,
    first_name  TEXT    NOT NULL,
    last_name   TEXT    NOT NULL,
    role        TEXT    NOT NULL DEFAULT 'user' CHECK (role IN ('user', 'admin')),
    active      INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at  TEXT    NOT NULL
);

-- An employee can have several cards. Only HMAC-SHA256(pepper, UID) is
-- stored, never the UID itself.
CREATE TABLE IF NOT EXISTS cards (
    id           INTEGER PRIMARY KEY,
    employee_id  INTEGER NOT NULL REFERENCES employees(id) ON DELETE CASCADE,
    uid_hash     TEXT    NOT NULL UNIQUE,
    label        TEXT,
    active       INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at   TEXT    NOT NULL
);

-- id equals the terminal's MQTT user name (e.g. terminal1).
CREATE TABLE IF NOT EXISTS terminals (
    id          TEXT    PRIMARY KEY,
    name        TEXT    NOT NULL,
    location    TEXT,
    active      INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at  TEXT    NOT NULL
);

-- At most one pending enrollment per terminal.
CREATE TABLE IF NOT EXISTS pending_enrollments (
    terminal_id  TEXT    PRIMARY KEY REFERENCES terminals(id) ON DELETE CASCADE,
    employee_id  INTEGER NOT NULL REFERENCES employees(id) ON DELETE CASCADE,
    label        TEXT,
    expires_at   TEXT    NOT NULL
);

-- Every check and enrollment attempt. Deliberately without foreign keys, so
-- the log survives when cards or employees are deleted.
CREATE TABLE IF NOT EXISTS access_log (
    id           INTEGER PRIMARY KEY,
    ts           TEXT    NOT NULL,
    terminal_id  TEXT    NOT NULL,
    uid_hash     TEXT,
    card_id      INTEGER,
    employee_id  INTEGER,
    result       TEXT    NOT NULL,
    reason       TEXT
);

CREATE INDEX IF NOT EXISTS idx_access_log_ts ON access_log(ts);

-- Who is currently logged in where. A person is logged in at one terminal
-- at most; a terminal can host several people.
CREATE TABLE IF NOT EXISTS sessions (
    employee_id  INTEGER PRIMARY KEY REFERENCES employees(id) ON DELETE CASCADE,
    terminal_id  TEXT    NOT NULL REFERENCES terminals(id) ON DELETE CASCADE,
    since        TEXT    NOT NULL
);
