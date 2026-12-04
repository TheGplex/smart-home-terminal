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
{"req": 17, "result": "granted", "name": "Gabriel B.", "role": "admin"}
```

| `result`     | Bedeutung                                            | `name`/`role` |
|--------------|------------------------------------------------------|---------------|
| `granted`    | Karte gültig, Mitarbeiter aktiv                      | ja            |
| `denied`     | unbekannt, gesperrt oder Mitarbeiter inaktiv         | nein          |
| `enrolled`   | Karte wurde dem vorgemerkten Mitarbeiter zugeordnet  | ja            |
| `error`      | Anfrage ungültig oder Terminal nicht freigeschaltet  | nein          |

Bei `denied` und `error` steht in `reason` ein kurzer Grund für Logs und Display.
Das Terminal zeigt bei `denied` nur "abgelehnt" an, Details bleiben im Log auf
dem Pi.

Kommt innerhalb von 3 s keine Antwort, gilt die Karte als abgelehnt
(Pi nicht erreichbar).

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
  Topics. Ein Terminal kann sich also nicht als anderes ausgeben.
- Die UID wird auf dem Pi sofort mit HMAC-SHA256 und einem geheimen Pepper
  gehasht. In Datenbank und Log steht nie die UID selbst.
- Terminals verbinden sich nur über TLS auf Port 8883 und vertrauen nur der
  eigenen CA des Pi. Port 1883 (Klartext) ist nur lokal auf dem Pi erreichbar.
