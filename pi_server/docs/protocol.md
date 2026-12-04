# MQTT-Protokoll Terminal ↔ Pi

Alle Topics beginnen mit `sht/`. Jedes Terminal meldet sich mit einem eigenen
MQTT-Benutzer an (`terminal1`, `terminal2`, ...). Dieser Benutzername ist
gleichzeitig die Terminal-ID in den Topics.

## RFID-Prüfung

| Richtung        | Topic                                  |
|-----------------|----------------------------------------|
| Terminal → Pi   | `sht/terminal/<id>/rfid/request`       |
| Pi → Terminal   | `sht/terminal/<id>/rfid/response`      |

Nicht retained. Der Pi antwortet mit QoS 1. Die Terminals senden mit QoS 0,
weil die Bibliothek PubSubClient nur so senden kann. Geht eine Anfrage
verloren, greift der Timeout.

### Anfrage

```json
{"req": 17, "uid": "04A1B2C3D4E5F6"}
```

| Feld  | Typ    | Bedeutung                                                   |
|-------|--------|-------------------------------------------------------------|
| `req` | Zahl   | vom Terminal fortlaufend vergeben, kommt in der Antwort zurück |
| `uid` | String | Karten-UID als Hex, Großbuchstaben, ohne Trennzeichen, 4 bis 10 Byte |

### Antwort

```json
{"req": 17, "result": "granted", "name": "Gabriel B.", "role": "admin", "session": "login"}
```

| `result`     | Bedeutung                                            | `name`/`role` |
|--------------|------------------------------------------------------|---------------|
| `granted`    | Karte gültig, Mitarbeiter aktiv; `session` sagt, ob angemeldet (`login`) oder abgemeldet (`logout`) wurde | ja |
| `denied`     | unbekannt, gesperrt oder Mitarbeiter inaktiv         | nein          |
| `enrolled`   | Karte wurde dem vorgemerkten Mitarbeiter zugeordnet  | ja            |
| `error`      | Anfrage ungültig oder Terminal nicht freigeschaltet  | nein          |

Bei `denied` und `error` steht in `reason` ein kurzer Grund für Logs und Display.
Das Terminal zeigt bei `denied` nur "abgelehnt" an, Details bleiben im Log auf
dem Pi.

Kommt innerhalb von 3 s keine Antwort, gilt die Karte als abgelehnt
(Pi nicht erreichbar).

## Anmelden und Abmelden

Eine gültige Karte meldet ihre Person am Terminal an. Dieselbe Karte am selben
Terminal erneut auflegen meldet sie wieder ab. Wer sich an einem anderen
Terminal anmeldet, wird am bisherigen automatisch abgemeldet: Eine Person ist
immer nur an einem Terminal angemeldet, an einem Terminal können aber mehrere
Personen angemeldet sein.

Weitere Wege zum Abmelden:

- **Menü am Terminal:** Anfrage an `sht/terminal/<id>/session/request`

  ```json
  {"req": 5, "action": "logout", "employee": 3}
  ```

  Antwort auf `sht/terminal/<id>/session/response`: `{"req": 5, "result": "ok"}`
  oder `{"req": 5, "result": "error", "reason": "not_logged_in_here"}`. Ein
  Terminal kann nur Personen abmelden, die bei ihm angemeldet sind.
- **Automatisch** jeden Abend zur Uhrzeit `sessions.auto_logout` in der
  Konfiguration (Standard 22:00). Startet der Dienst erst nach dieser Uhrzeit,
  meldet er erst am nächsten Abend ab.
- **Admin auf dem Pi:** `sht-admin session logout <id>` oder `--all`

## Anwesenheit

Der Pi veröffentlicht auf `sht/presence` (QoS 1, **retained**) alle aktiven
Mitarbeiter mit ihrem Status, sobald sich etwas ändert:

```json
{"people": [
  {"id": 1, "name": "Gabriel B.", "online": true, "terminal": "terminal1", "place": "Eingang"},
  {"id": 3, "name": "Mia K.", "online": false}
]}
```

Weil die Nachricht retained ist, bekommt ein Terminal die aktuelle Liste sofort
beim Abonnieren, auch direkt nach dem Einschalten. Terminals dürfen sie nur
lesen.

## Anlernen

Das Terminal kennt keinen eigenen Anlernmodus. Ein Admin merkt auf dem Pi einen
Mitarbeiter für ein bestimmtes Terminal vor:

```bash
python -m rfid_service.manage enroll --employee 3 --terminal terminal1
```

Die nächste Karte, die an diesem Terminal innerhalb von 60 s aufgelegt wird,
wird diesem Mitarbeiter zugeordnet. Das Terminal bekommt `enrolled` zurück.

## Sicherheit

- Die Mosquitto-ACL (`mosquitto/acl`) erlaubt jedem Terminal nur seine eigenen
  Anfrage- und Antwort-Topics und auf `sht/presence` nur Lesen. Ein Terminal
  kann sich also weder als anderes ausgeben noch die Anwesenheit fälschen.
- Die UID wird auf dem Pi sofort mit HMAC-SHA256 und einem geheimen Pepper
  gehasht. In Datenbank und Log steht nie die UID selbst.
- Terminals verbinden sich nur über TLS auf Port 8883 und vertrauen nur der
  eigenen CA des Pi. Port 1883 (Klartext) ist nur lokal auf dem Pi erreichbar.
