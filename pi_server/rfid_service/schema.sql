-- Zentrale Datenbank für die RFID-Zugangsprüfung (SQLite)
-- Zeitstempel: UTC im ISO-8601-Format

PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS employees (
    id          INTEGER PRIMARY KEY,
    first_name  TEXT    NOT NULL,
    last_name   TEXT    NOT NULL,
    role        TEXT    NOT NULL DEFAULT 'user' CHECK (role IN ('user', 'admin')),
    active      INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at  TEXT    NOT NULL
);

-- Ein Mitarbeiter kann mehrere Karten haben. Gespeichert wird nur
-- HMAC-SHA256(pepper, UID), nie die UID selbst.
CREATE TABLE IF NOT EXISTS cards (
    id           INTEGER PRIMARY KEY,
    employee_id  INTEGER NOT NULL REFERENCES employees(id) ON DELETE CASCADE,
    uid_hash     TEXT    NOT NULL UNIQUE,
    label        TEXT,
    active       INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at   TEXT    NOT NULL
);

-- id entspricht dem MQTT-Benutzernamen des Terminals (z. B. terminal1).
CREATE TABLE IF NOT EXISTS terminals (
    id          TEXT    PRIMARY KEY,
    name        TEXT    NOT NULL,
    location    TEXT,
    active      INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
    created_at  TEXT    NOT NULL
);

-- Höchstens ein vorgemerktes Anlernen pro Terminal.
CREATE TABLE IF NOT EXISTS pending_enrollments (
    terminal_id  TEXT    PRIMARY KEY REFERENCES terminals(id) ON DELETE CASCADE,
    employee_id  INTEGER NOT NULL REFERENCES employees(id) ON DELETE CASCADE,
    label        TEXT,
    expires_at   TEXT    NOT NULL
);

-- Jeder Prüf- und Anlernversuch. Bewusst ohne Fremdschlüssel, damit das Log
-- erhalten bleibt, auch wenn Karten oder Mitarbeiter gelöscht werden.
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

-- Wer ist gerade wo angemeldet. Eine Person ist höchstens an einem Terminal
-- angemeldet, an einem Terminal können mehrere Personen angemeldet sein.
CREATE TABLE IF NOT EXISTS sessions (
    employee_id  INTEGER PRIMARY KEY REFERENCES employees(id) ON DELETE CASCADE,
    terminal_id  TEXT    NOT NULL REFERENCES terminals(id) ON DELETE CASCADE,
    since        TEXT    NOT NULL
);
