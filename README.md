# Smart-Home-Terminal

Projektarbeit 4CHELS, HTBLuVA St. Pölten.

ESP32-S3-Terminals mit Display, Drehencoder, RFID und Sprechanlage (SIP über
Asterisk). Ein Raspberry Pi dient als Zentrale: Er nimmt die Sprachverbindungen an und
verwaltet über MQTT die Nutzer und Sensordaten.

## Aufbau des Repositorys

| Ordner    | Inhalt                                                        |
|-----------|---------------------------------------------------------------|
| `NFC_DB/` | RFID-Zugangsprüfung (RC522) mit lokaler Nutzerdatenbank, Vorversion |
| `pi_server/` | Zentrale auf dem Raspberry Pi: MQTT-Broker, später Datenbank und Telefonie |

Weitere Bausteine (Display/UI, Audio/SIP) folgen als eigene Ordner.

## Entwicklung

Die Firmware-Projekte sind PlatformIO-Projekte. Öffne den jeweiligen Ordner
(z. B. `NFC_DB/`) direkt in VS Code mit der PlatformIO-Erweiterung.
