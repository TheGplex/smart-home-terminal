# pi_server: Zentrale auf dem Raspberry Pi

Läuft auf einem Raspberry Pi 400 mit Raspberry Pi OS Lite (64-bit).

| Dienst    | Aufgabe                                      | Stand       |
|-----------|----------------------------------------------|-------------|
| Mosquitto | MQTT-Broker zwischen Terminals und Pi        | läuft       |
| SQLite    | zentrale Mitarbeiter- und Kartendatenbank    | geplant     |
| Python    | beantwortet RFID-Anfragen der Terminals      | geplant     |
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

## Mosquitto einrichten

```bash
sudo apt install -y mosquitto mosquitto-clients

# Benutzer anlegen (-c nur beim ersten Mal, legt die Datei neu an)
sudo mosquitto_passwd -c /etc/mosquitto/passwd server
sudo mosquitto_passwd /etc/mosquitto/passwd terminal1
sudo chown mosquitto: /etc/mosquitto/passwd
sudo chmod 0700 /etc/mosquitto/passwd

sudo cp mosquitto/sht.conf /etc/mosquitto/conf.d/sht.conf
sudo systemctl enable mosquitto
sudo systemctl restart mosquitto
```

Jedes Terminal bekommt einen eigenen Benutzer (`terminal1`, `terminal2`, ...),
damit sich ein einzelnes Gerät sperren lässt.

### Test

```bash
# Fenster 1
mosquitto_sub -h localhost -u server -t 'test/#' -v
# Fenster 2
mosquitto_pub -h localhost -u terminal1 -t test/hallo -m "hallo"
# muss abgelehnt werden:
mosquitto_pub -h localhost -t test/hallo -m "ohne login"
```

`-P` weglassen, dann wird das Passwort abgefragt und landet nicht in der
Shell-History.

## Sicherheit

- Passwörter und die Datei `passwd` kommen **nicht** ins Repository.
- Noch offen: TLS auf Port 8883 und Topic-Rechte (ACL), damit ein Terminal
  nur seine eigenen Topics nutzen kann.
