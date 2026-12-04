# NFC_DB: RFID-Zugangsprüfung

Liest Karten mit einem RC522 (13,56 MHz, MIFARE/NTAG) und prüft sie per MQTT
gegen die zentrale Mitarbeiterdatenbank auf dem Raspberry Pi
(siehe [`pi_server/`](../pi_server)).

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

## Zugangsdaten

`include/secrets.example.h` nach `include/secrets.h` kopieren und WLAN sowie
MQTT-Benutzer eintragen.

Das CA-Zertifikat des Pi kommt in `include/mqtt_ca.h`. Auf dem Pi erzeugen:

```bash
sudo ~/smart-home-terminal/pi_server/deploy/ca-header.sh > ~/mqtt_ca.h
```

Am Laptop im Ordner `NFC_DB` holen:

```powershell
scp gabriel@bolena.local:mqtt_ca.h include/mqtt_ca.h
```

Beide Dateien stehen in `.gitignore`. `secrets.h` ist in `.gitignore` und kommt nie ins
Repository. Ohne die Datei bricht der Build mit einem Hinweis ab.

Auf dem Pi muss das Terminal angelegt sein:

```bash
sudo mosquitto_passwd /etc/mosquitto/passwd terminal1
sudo systemctl restart mosquitto
sht-admin terminal add terminal1 "Eingang"
```

`MQTT_HOST` darf ein `.local`-Name sein, er wird per mDNS aufgelöst. Klappt das
im Netz nicht, die IP des Pi eintragen.

## Bauen und Flashen

```
pio run -e lolin32 -t upload
pio device monitor
```

Für den S3 `-e esp32s3` verwenden. Standard ist `lolin32`.

Beim Start meldet die Firmware die RC522-Version. `0x91` oder `0x92` heißt,
der Chip antwortet. Bei `0x00` oder `0xFF` stimmt die Verdrahtung nicht.
Nachbauten melden teils andere Werte und funktionieren trotzdem.

## Bedienung

Karte auflegen. Die Konsole (115200 Baud) zeigt das Ergebnis:

| Ausgabe                          | Bedeutung                                   |
|----------------------------------|---------------------------------------------|
| `ANGEMELDET: Willkommen, Gabriel B. (admin)` | Karte gültig, jetzt an diesem Terminal angemeldet |
| `ABGEMELDET: Auf Wiedersehen, Gabriel B.` | dieselbe Karte erneut aufgelegt          |
| `ANGELERNT: Karte gehoert jetzt ...` | Karte wurde dem vorgemerkten Mitarbeiter zugeordnet |
| `ABGELEHNT (unknown_card)`       | unbekannt, gesperrt oder Mitarbeiter inaktiv |
| `ABGELEHNT: keine Antwort vom Pi`| Pi antwortet nicht innerhalb von 3 s        |
| `ABGELEHNT: keine Verbindung zum Pi` | keine WLAN- oder MQTT-Verbindung        |

Scheitert die Verbindung mit `Status -2` und einem TLS-Fehlertext, passt meist
das CA-Zertifikat nicht zum Pi oder der Port ist nicht 8883.

Mitarbeiter anlegen, Karten anlernen und sperren läuft auf dem Pi:

```bash
sht-admin employee add Gabriel Bolena --role admin
sht-admin enroll --employee 1 --terminal terminal1   # dann Karte am Terminal auflegen
sht-admin log
```

Konsolenbefehle zur Diagnose:

| Befehl   | Wirkung                              |
|----------|--------------------------------------|
| `status` | WLAN (inkl. Signalstärke), MQTT, Reader |
| `anwesend` | alle Mitarbeiter: wo angemeldet oder offline |
| `abmelden ID` | Person an diesem Terminal abmelden (ID aus `anwesend`) |
| `reader` | RC522 prüfen und neu starten         |
| `help`   | Hilfe                                |

## Aufbau

| Datei             | Aufgabe                                              |
|-------------------|------------------------------------------------------|
| `src/card_reader` | RC522 ansteuern, UIDs liefern, Selbstheilung         |
| `src/net`         | WLAN und MQTT über TLS, automatischer Wiederaufbau   |
| `src/remote_auth` | Kartenprüfung beim Pi, Antwort zuordnen, Timeout     |
| `src/presence`    | Anwesenheitsliste vom Pi, Abmelden über das Terminal |
| `src/main.cpp`    | Ablauf und Konsolenbefehle                           |

Das Protokoll steht in [`pi_server/docs/protocol.md`](../pi_server/docs/protocol.md).
Die frühere lokale Datenbank auf LittleFS ist in der Git-Historie erhalten.

## Sicherheit

- Das Terminal speichert keine Nutzer und keine Karten. Entschieden wird
  nur auf dem Pi, wo die UID sofort mit HMAC-SHA256 gehasht wird.
- Ohne Verbindung zum Pi wird jede Karte abgelehnt (fail closed).
- Jedes Terminal hat einen eigenen MQTT-Benutzer und darf per ACL nur seine
  eigenen Topics nutzen.
- Die Verbindung zum Pi läuft nur über TLS (Port 8883). Das Terminal vertraut
  nur der eigenen CA des Pi.
- Die Gültigkeitsdaten des Zertifikats prüft der ESP32 nicht, weil er ohne
  NTP keine Uhrzeit kennt.
- **Grenzen:** Die UID ist kein Geheimnis: Bei MIFARE Classic lässt sie sich auf
  eine andere Karte kopieren. Echten Schutz gegen geklonte Karten gibt nur
  Challenge-Response (z. B. DESFire mit einem PN532).
- Wer das Terminal in der Hand hat, kann WLAN- und MQTT-Passwort aus dem Flash
  lesen. Ein gestohlenes Terminal wird deshalb auf dem Pi gesperrt
  (`sht-admin terminal disable terminal1`, MQTT-Benutzer löschen).
