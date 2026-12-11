# Smart Home Terminal

Diploma-style project (4CHELS), HTBLuVA St. Pölten.

ESP32-S3 terminals with a display, rotary encoder, RFID reader and intercom
(SIP via Asterisk). A Raspberry Pi acts as the central server: it handles the
voice connections and manages users and sensor data over MQTT.

## Repository layout

| Folder    | Contents                                                      |
|-----------|---------------------------------------------------------------|
| `terminal/` | Terminal firmware: card reader, display and connection to the Pi in one modular firmware |
| `NFC_DB/` | Earlier: RFID access control with console only (reference until `terminal` runs on hardware) |
| `terminal_ui/` | Earlier: user interface with demo data (reference until `terminal` runs on hardware) |
| `pi_server/` | Central server on the Raspberry Pi: MQTT broker, employee database, RFID service |

Further components (audio/SIP) will follow in their own folders.

Parts, power and pin assignments: [`docs/hardware.md`](docs/hardware.md).

System overview (block diagram): [`docs/system-overview.png`](docs/system-overview.png)

![System overview](docs/system-overview.png)

## Development

The firmware projects are PlatformIO projects. Open the respective folder
(e.g. `NFC_DB/`) directly in VS Code with the PlatformIO extension.
