# NFC_DB: RFID access control

Reads cards with an RC522 (13.56 MHz, MIFARE/NTAG) and checks them via MQTT
against the central employee database on the Raspberry Pi
(see [`pi_server/`](../pi_server)).

## Wiring

Power the RC522 **with 3.3 V only**. IRQ stays unconnected.

| RC522    | LOLIN32 (`lolin32`) | ESP32-S3 (`esp32s3`) |
|----------|---------------------|----------------------|
| 3.3V     | 3V3                 | 3V3                  |
| GND      | GND                 | GND                  |
| SDA (SS) | GPIO5               | GPIO15               |
| SCK      | GPIO18              | GPIO12               |
| MOSI     | GPIO23              | GPIO11               |
| MISO     | GPIO19              | GPIO13               |
| RST      | GPIO22              | GPIO16               |

The pins are defined in `platformio.ini` and follow [`docs/hardware.md`](../docs/hardware.md).

## Credentials

Copy `include/secrets.example.h` to `include/secrets.h` and fill in the WLAN
and MQTT user.

The Pi's CA certificate goes into `include/mqtt_ca.h`. Generate it on the Pi:

```bash
sudo ~/smart-home-terminal/pi_server/deploy/ca-header.sh > ~/mqtt_ca.h
```

Fetch it on the laptop in the `NFC_DB` folder:

```powershell
scp gabriel@bolena.local:mqtt_ca.h include/mqtt_ca.h
```

Both files are in `.gitignore` and never go into the repository. Without them
the build stops with a hint.

The terminal must be registered on the Pi:

```bash
sudo mosquitto_passwd /etc/mosquitto/passwd terminal1
sudo systemctl restart mosquitto
sht-admin terminal add terminal1 "Entrance"
```

`MQTT_HOST` may be a `.local` name; it is resolved via mDNS. If that does not
work on the network, enter the Pi's IP.

## Build and flash

```
pio run -e lolin32 -t upload
pio device monitor
```

Use `-e esp32s3` for the S3. The default is `lolin32`.

At startup the firmware reports the RC522 version. `0x91` or `0x92` means the
chip responds. `0x00` or `0xFF` means the wiring is wrong. Clones sometimes
report other values and still work.

## Usage

Present a card. The console (115200 baud) shows the result:

| Output                           | Meaning                                     |
|----------------------------------|---------------------------------------------|
| `LOGGED IN: Welcome, Gabriel B. (admin)` | card valid, now logged in at this terminal |
| `LOGGED OUT: Goodbye, Gabriel B.` | same card presented again                  |
| `ENROLLED: card now belongs to ...` | card was assigned to the pending employee |
| `DENIED (unknown_card)`          | unknown, blocked, or employee inactive      |
| `DENIED: no response from the Pi`| the Pi did not answer within 3 s            |
| `DENIED: no connection to the Pi`| no WLAN or MQTT connection                  |

If the connection fails with `state -2` and a TLS error text, the CA
certificate usually does not match the Pi or the port is not 8883.

Adding employees and enrolling or blocking cards is done on the Pi:

```bash
sht-admin employee add Gabriel Bolena --role admin
sht-admin enroll --employee 1 --terminal terminal1   # then present the card at the terminal
sht-admin log
```

Console commands for diagnostics:

| Command  | Effect                               |
|----------|--------------------------------------|
| `status` | WLAN (incl. signal strength), MQTT, reader |
| `presence` | all employees: where logged in, or offline |
| `logout ID` | log a person out at this terminal (ID from `presence`) |
| `reader` | check and restart the RC522          |
| `help`   | help                                 |

## Structure

| File              | Purpose                                              |
|-------------------|------------------------------------------------------|
| `src/card_reader` | drives the RC522, delivers UIDs, self-healing        |
| `src/net`         | WLAN and MQTT over TLS, automatic reconnect          |
| `src/remote_auth` | card check with the Pi, response matching, timeout   |
| `src/presence`    | presence list from the Pi, logout via the terminal   |
| `src/main.cpp`    | main flow and console commands                       |

The protocol is described in [`pi_server/docs/protocol.md`](../pi_server/docs/protocol.md).
The earlier local database on LittleFS is preserved in the git history.

## Security

- The terminal stores no users and no cards. Decisions are made only on the
  Pi, where the UID is hashed immediately with HMAC-SHA256.
- Without a connection to the Pi every card is denied (fail closed).
- Each terminal has its own MQTT user and may only use its own topics (ACL).
- The connection to the Pi runs over TLS only (port 8883). The terminal
  trusts only the Pi's private CA.
- The ESP32 does not check the certificate's validity dates because it has no
  clock without NTP.
- **Limits:** the UID is not a secret; with MIFARE Classic it can be copied to
  another card. Only challenge-response (e.g. DESFire with a PN532) protects
  against cloned cards.
- Anyone holding the terminal can read the WLAN and MQTT passwords from flash.
  A stolen terminal is therefore disabled on the Pi
  (`sht-admin terminal disable terminal1`, delete its MQTT user).
