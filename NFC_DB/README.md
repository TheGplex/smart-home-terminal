# NFC_DB: RFID-Zugangsprüfung (Vorversion)

Liest Karten mit einem RC522 (13,56 MHz, MIFARE/NTAG) und prüft sie gegen eine
lokale Nutzerdatenbank auf dem ESP32. Später übernimmt der Raspberry Pi die
Datenbank, und das Terminal fragt ihn über MQTT.

## Verdrahtung

Den RC522 **nur mit 3,3 V** versorgen. IRQ bleibt frei.

| RC522    | LOLIN32 (`lolin32`) | ESP32-S3 (`esp32s3`) |
|----------|---------------------|----------------------|
| 3.3V     | 3V3                 | 3V3                  |
| GND      | GND                 | GND                  |
| SDA (SS) | GPIO5               | GPIO10               |
| SCK      | GPIO18              | GPIO12               |
| MOSI     | GPIO23              | GPIO11               |
| MISO     | GPIO19              | GPIO13               |
| RST      | GPIO22              | GPIO9                |

Die Pins stehen in `platformio.ini` und lassen sich dort pro Board ändern.

## Bauen und Flashen

```
pio run -e lolin32 -t upload
pio device monitor
```

Für den S3 `-e esp32s3` verwenden. Standard ist `lolin32`.

Beim Start meldet die Firmware die RC522-Version. `0x91` oder `0x92` heißt,
der Chip antwortet. Bei `0x00` oder `0xFF` stimmt die Verdrahtung nicht.
Nachbauten melden teils andere Werte und funktionieren trotzdem.

## Bedienung (serielle Konsole, 115200 Baud)

| Befehl                  | Wirkung                                         |
|-------------------------|-------------------------------------------------|
| `enroll <Name> [Rolle]` | nächste Karte anlernen (Standardrolle `user`, 15 s Zeit) |
| `cancel`                | Anlernen abbrechen                              |
| `list`                  | alle Nutzer anzeigen                            |
| `del <Name>`            | Nutzer löschen                                  |
| `wipe`                  | alle Nutzer löschen                             |

Jede aufgelegte Karte wird mit `ERLAUBT: Name (Rolle)` oder `ABGELEHNT`
quittiert. Eine Karte wird erst wieder gelesen, wenn sie entfernt und neu
aufgelegt wurde.

## Aufbau

| Datei             | Aufgabe                                              |
|-------------------|------------------------------------------------------|
| `src/card_reader` | RC522 ansteuern, UIDs liefern                        |
| `src/user_db`     | Nutzerdatenbank auf LittleFS, Hashing, Prüfung       |
| `src/main.cpp`    | Ablauf und serielle Befehle                          |

`user_db::verify()` ist die einzige Stelle, die beim Umstieg auf MQTT ersetzt
wird. Reader und Ablauf bleiben gleich.

## Sicherheit

- Gespeichert wird `SHA-256(Salt || UID)`, nie die UID im Klartext. Der Salt
  wird beim ersten Start zufällig erzeugt und bleibt auf dem Gerät.
- Die Datenbank wird über eine Temporärdatei geschrieben, damit ein Stromausfall
  sie nicht zerstört.
- **Grenze:** Die UID ist kein Geheimnis. Bei MIFARE Classic und einfachen Tags
  lässt sie sich auslesen und auf eine andere Karte kopieren. Der Hash schützt
  die gespeicherten Daten, nicht vor geklonten Karten. Echten Schutz gibt nur
  Challenge-Response (z. B. MIFARE DESFire oder NTAG mit Passwort), dafür
  braucht es einen passenden Reader wie den PN532.
- Die Konsole hat keine Anmeldung. Wer USB-Zugriff hat, kann Nutzer anlegen.
  In der Endversion übernimmt die Verwaltung der Pi.

## Nächste Schritte

- Datenbank auf den Raspberry Pi verlegen, Prüfung über MQTT
- Ergebnis auf dem Display statt auf der Konsole anzeigen
