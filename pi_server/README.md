# pi_server: Zentrale auf dem Raspberry Pi

Läuft auf einem Raspberry Pi 400 mit Raspberry Pi OS Lite (64-bit).

| Dienst    | Aufgabe                                      | Stand       |
|-----------|----------------------------------------------|-------------|
| Mosquitto | MQTT-Broker zwischen Terminals und Pi        | läuft       |
| SQLite    | zentrale Mitarbeiter- und Kartendatenbank    | läuft       |
| Python    | beantwortet RFID-Anfragen der Terminals (`sht-rfid`) | läuft |
| Asterisk  | SIP-Telefonie zwischen den Terminals         | geplant     |

## Netzwerk

Pi und Terminals hängen im Schul-WLAN `HTL-WLAN-IoT` (WPA2-Personal).
Messung Laptop zu Pi im IoT-WLAN am 04.12.2026, früh am Morgen:

| Messung                     | Ergebnis              |
|-----------------------------|-----------------------|
| TCP Laptop zu Pi            | 64 Mbit/s             |
| TCP Pi zu Laptop            | 62 Mbit/s             |
| UDP 200 kbit/s, 30 s        | Jitter 0,8 ms, 0 % Verlust |
| Ping (Mittel/Max)           | 9 ms / 28 ms          |

Die Geräte erreichen sich gegenseitig (keine Client Isolation). Ein Gespräch
mit G.711 braucht etwa 87 kbit/s pro Richtung. Noch offen: Messung während
des Unterrichts und Freigabe durch die Schul-IT.

## Installation

Repository auf den Pi klonen und das Installationsskript ausführen:

```bash
git clone https://github.com/TheGplex/smart-home-terminal.git
cd smart-home-terminal
sudo pi_server/deploy/install.sh
```

Das Skript richtet ein:

| Was                         | Wo                                         |
|-----------------------------|--------------------------------------------|
| Systembenutzer ohne Login   | `sht`                                      |
| Python-Umgebung             | `/opt/sht/venv`                            |
| Konfiguration               | `/etc/sht/rfid_service.toml`               |
| Geheimnisse (0640, root:sht)| `/etc/sht/pepper`, `/etc/sht/mqtt_password`|
| Datenbank                   | `/var/lib/sht/rfid.db`                     |
| Broker-Konfiguration        | `/etc/mosquitto/conf.d/sht.conf`, `/etc/mosquitto/acl` |
| eigene CA (nur root)        | `/etc/sht/tls/ca.key`, `/etc/sht/tls/ca.crt` |
| TLS-Zertifikat des Brokers  | `/etc/mosquitto/certs/server.crt`, `server.key` |
| Dienst                      | `sht-rfid.service`                         |
| Admin-Befehl                | `/usr/local/bin/sht-admin`                 |

Es kann nach jedem `git pull` erneut laufen. Pepper, MQTT-Passwort,
Konfiguration und Datenbank werden dabei nie überschrieben.

**Der Pepper (`/etc/sht/pepper`) darf nie verloren gehen oder sich ändern.**
Ohne ihn passt keine angelernte Karte mehr. Dasselbe gilt für die CA
(`/etc/sht/tls/ca.key` und `ca.crt`): Ohne sie müssen alle Terminals neu
geflasht werden. Beides gehört in die Sicherung, aber nie ins Repository.

### TLS

| Port | Wer               | Verschlüsselung                     |
|------|-------------------|-------------------------------------|
| 8883 | Terminals im WLAN | TLS, Zertifikat der eigenen CA      |
| 1883 | nur `localhost`   | keine, für den RFID-Dienst und Tests |

Das CA-Zertifikat für die Terminals als Header erzeugen und am Laptop per
`scp` holen (Details im README von `NFC_DB`):

```bash
sudo pi_server/deploy/ca-header.sh > ~/mqtt_ca.h
```

Das Server-Zertifikat enthält Hostname, `.local`-Name und die IPv4-Adressen des
Pi. Ändert sich die IP, neu ausstellen (die CA bleibt, die Terminals müssen
nicht neu geflasht werden):

```bash
sudo pi_server/deploy/make-certs.sh --renew
sudo systemctl restart mosquitto
```

Der Dienst meldet sich als MQTT-Benutzer `server` mit einem Zufallspasswort an.
Terminals bekommen eigene Benutzer:

```bash
sudo mosquitto_passwd /etc/mosquitto/passwd terminal1
sudo systemctl restart mosquitto
sht-admin terminal add terminal1 "Eingang" --location "Raum 214"
```

## Verwaltung

```bash
sht-admin employee add Gabriel Bolena --role admin
sht-admin employee list
sht-admin enroll --employee 1 --terminal terminal1   # nächste Karte dort zuordnen
sht-admin card list
sht-admin card block 3                                # verlorene Karte sperren
sht-admin employee disable 2                          # Mitarbeiter sperren
sht-admin session list                                # wer ist wo angemeldet
sht-admin session logout 2                            # Person abmelden (--all: alle)
sht-admin log                                         # letzte Zugriffe
```

Dienst und Logs:

```bash
systemctl status sht-rfid
journalctl -u sht-rfid -f
```

## Ohne Terminal testen

`mosquitto_rr` schickt eine Anfrage und wartet auf die Antwort, wie ein
Terminal, hier über TLS:

```bash
sudo cp /etc/sht/tls/ca.crt /tmp/sht-ca.crt
mosquitto_rr -h localhost -p 8883 --cafile /tmp/sht-ca.crt -u terminal1 -P 'PASSWORT' \
  -t sht/terminal/terminal1/rfid/request -e sht/terminal/terminal1/rfid/response \
  -m '{"req":1,"uid":"04A1B2C3"}'
```

Das Protokoll steht in [`docs/protocol.md`](docs/protocol.md).

## Entwicklung

```bash
cd pi_server
python3 -m venv .venv && . .venv/bin/activate
pip install -e ".[dev]"
pytest
```

## Sicherheit

- Passwörter und die Datei `passwd` kommen **nicht** ins Repository.
- Jedes Terminal darf per ACL nur seine eigenen Topics nutzen.
- Karten-UIDs werden mit HMAC-SHA256 und dem Pepper gehasht, in Datenbank und
  Log steht nie eine UID.
- Der Dienst läuft als eigener Benutzer mit systemd-Härtung und darf nur in
  `/var/lib/sht` schreiben.
- Terminals sprechen nur TLS (Port 8883) mit dem Broker. Klartext auf 1883
  ist nur lokal auf dem Pi erreichbar.
- Die Terminals prüfen, ob das Zertifikat von der eigenen CA stammt und auf
  ihren `MQTT_HOST` ausgestellt ist. Der CA-Schlüssel liegt nur für root lesbar
  auf dem Pi.
