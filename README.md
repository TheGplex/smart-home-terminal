# Smart-Home-Terminal

Projektarbeit 4CHELS, HTBLuVA St. Pölten.

ESP32-S3-Terminals mit Display, Drehencoder, RFID und Sprechanlage (SIP über
Asterisk). Ein Raspberry Pi dient als Zentrale: Er nimmt die Sprachverbindungen an und
verwaltet über MQTT die Nutzer und Sensordaten.

## Aufbau des Repositorys

| Ordner    | Inhalt                                                        |
|-----------|---------------------------------------------------------------|
| `NFC_DB/` | RFID-Zugangsprüfung am Terminal (RC522), prüft per MQTT gegen den Pi |
| `terminal_ui/` | Bedienoberfläche (LVGL, ILI9341, Drehencoder), im Wokwi-Simulator lauffähig |
| `pi_server/` | Zentrale auf dem Raspberry Pi: MQTT-Broker, Mitarbeiterdatenbank, RFID-Dienst |

Weitere Bausteine (Audio/SIP) folgen als eigene Ordner.

## Entwicklung

Die Firmware-Projekte sind PlatformIO-Projekte. Öffne den jeweiligen Ordner
(z. B. `NFC_DB/`) direkt in VS Code mit der PlatformIO-Erweiterung.
