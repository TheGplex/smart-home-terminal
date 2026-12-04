# MQTT protocol terminal ↔ Pi

All topics start with `sht/`. Each terminal logs in with its own MQTT user
(`terminal1`, `terminal2`, ...). This user name is also the terminal ID in the
topics.

## RFID check

| Direction       | Topic                                  |
|-----------------|----------------------------------------|
| Terminal → Pi   | `sht/terminal/<id>/rfid/request`       |
| Pi → Terminal   | `sht/terminal/<id>/rfid/response`      |

Not retained. The Pi answers with QoS 1. The terminals publish with QoS 0
because the PubSubClient library can only publish that way. If a request is
lost, the timeout applies.

### Request

```json
{"req": 17, "uid": "04A1B2C3D4E5F6"}
```

| Field | Type   | Meaning                                                     |
|-------|--------|-------------------------------------------------------------|
| `req` | number | sequence number chosen by the terminal, echoed in the response |
| `uid` | string | card UID as hex, upper case, no separators, 4 to 10 bytes   |

### Response

```json
{"req": 17, "result": "granted", "name": "Gabriel B.", "role": "admin", "session": "login"}
```

| `result`     | Meaning                                              | `name`/`role` |
|--------------|------------------------------------------------------|---------------|
| `granted`    | card valid, employee active; `session` says whether the person was logged in (`login`) or out (`logout`) | yes |
| `denied`     | unknown, blocked, or employee inactive               | no            |
| `enrolled`   | card was assigned to the pending employee            | yes           |
| `error`      | invalid request or terminal not registered           | no            |

With `denied` and `error`, `reason` holds a short reason for logs and the
display. On `denied` the terminal only shows "denied"; details stay in the
log on the Pi.

If no response arrives within 3 s, the card counts as denied (Pi not
reachable).

## Login and logout

A valid card logs its person in at the terminal. Presenting the same card at
the same terminal again logs them out. Logging in at another terminal logs the
person out at the previous one: a person is always logged in at one terminal
only, but a terminal can host several people.

Other ways to log out:

- **Terminal menu:** request on `sht/terminal/<id>/session/request`

  ```json
  {"req": 5, "action": "logout", "employee": 3}
  ```

  Response on `sht/terminal/<id>/session/response`: `{"req": 5, "result": "ok"}`
  or `{"req": 5, "result": "error", "reason": "not_logged_in_here"}`. A
  terminal can only log out people who are logged in there.
- **Automatically** every evening at `sessions.auto_logout` from the
  configuration (default 22:00). If the service starts after that time, it
  logs everyone out on the next evening.
- **Admin on the Pi:** `sht-admin session logout <id>` or `--all`

## Presence

Whenever something changes, the Pi publishes all active employees with their
status on `sht/presence` (QoS 1, **retained**):

```json
{"people": [
  {"id": 1, "name": "Gabriel B.", "online": true, "terminal": "terminal1", "place": "Entrance"},
  {"id": 3, "name": "Mia K.", "online": false}
]}
```

Because the message is retained, a terminal gets the current list as soon as
it subscribes, even right after power-up. Terminals may only read it.

## Enrollment

The terminal has no enrollment mode of its own. An admin marks an employee as
pending for a specific terminal on the Pi:

```bash
sht-admin enroll --employee 3 --terminal terminal1
```

The next card presented at that terminal within 60 s is assigned to this
employee. The terminal receives `enrolled`.

## Security

- The Mosquitto ACL (`mosquitto/acl`) only allows each terminal its own
  request and response topics, and read-only access to `sht/presence`. A
  terminal can neither impersonate another one nor forge presence.
- The Pi hashes the UID immediately with HMAC-SHA256 and a secret pepper. The
  UID itself never appears in the database or the log.
- Terminals connect only via TLS on port 8883 and trust only the Pi's private
  CA. Port 1883 (plain text) is reachable only locally on the Pi.
