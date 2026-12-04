# Smart Home Terminal

Diploma-style project (4CHELS), HTBLuVA St. Pölten.

ESP32-S3 terminals with a display, rotary encoder, RFID reader and intercom
(SIP via Asterisk). A Raspberry Pi acts as the central server: it handles the
voice connections and manages users and sensor data over MQTT.

## Repository layout

| Folder    | Contents                                                      |
|-----------|---------------------------------------------------------------|
| `NFC_DB/` | RFID access control on the terminal (RC522), checks cards against the Pi via MQTT |
| `terminal_ui/` | User interface (LVGL, ILI9341, rotary encoder), runs in the Wokwi simulator |
| `pi_server/` | Central server on the Raspberry Pi: MQTT broker, employee database, RFID service |

Further components (audio/SIP) will follow in their own folders.

Parts, power and pin assignments: [`docs/hardware.md`](docs/hardware.md).

## Development

The firmware projects are PlatformIO projects. Open the respective folder
(e.g. `NFC_DB/`) directly in VS Code with the PlatformIO extension.
