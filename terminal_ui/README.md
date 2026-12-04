# terminal_ui: Bedienoberfläche

LVGL 8.3 auf einem 2,8"-ILI9341 (240x320, Hochformat), bedient mit einem
Drehencoder. Läuft im Wokwi-Simulator in VS Code und unverändert auf dem
echten LOLIN32 mit Display.

Bildschirme:

- **Start:** Titel, Statuszeile, Feld "Karte auflegen" und ein Menü
  (Anrufen, Status, Einstellungen), das mit dem Encoder bedient wird
- **Ergebnis:** 3 s Vollbild in Grün (Willkommen / Angelernt), Rot
  (Abgelehnt) oder Grau (keine Verbindung zur Zentrale)

## Im Simulator starten

1. In VS Code die Erweiterung **Wokwi Simulator** installieren.
2. `F1` → **Wokwi: Request a new License** und im Browser bestätigen
   (kostenloses Wokwi-Konto).
3. Den Ordner `terminal_ui` in VS Code öffnen und bauen
   (PlatformIO, Umgebung `esp32dev`).
4. `diagram.json` öffnen oder `F1` → **Wokwi: Start Simulator**.

Im Simulator:

- Encoder drehen (Maus über dem Encoder, Pfeiltasten oder Klick auf die
  Pfeile) wählt einen Menüeintrag, Klick auf den Encoder-Knopf bestätigt.
- Ergebnis-Bildschirme über die serielle Konsole im Wokwi-Terminal:

| Befehl       | Anzeige                         |
|--------------|---------------------------------|
| `ok <Name>`  | Willkommen, Name                |
| `neu <Name>` | Angelernt, Name                 |
| `nein`       | Abgelehnt                       |
| `offline`    | Keine Verbindung zur Zentrale   |

## Verdrahtung

Gleich im Simulator (`diagram.json`) und am echten LOLIN32:

| Display (ILI9341) | ESP32  |   | Encoder (KY-040) | ESP32 |
|-------------------|--------|---|------------------|-------|
| VCC, LED          | 3V3    |   | VCC              | 3V3   |
| GND               | GND    |   | GND              | GND   |
| SCK               | GPIO18 |   | CLK              | GPIO32 |
| MOSI (SDI)        | GPIO23 |   | DT               | GPIO33 |
| MISO (SDO)        | GPIO19 |   | SW               | GPIO25 |
| CS                | GPIO15 |   |                  |       |
| DC (RS)           | GPIO16 |   |                  |       |
| RESET             | GPIO17 |   |                  |       |

Display und RC522 teilen sich später SCK/MOSI/MISO, jeder hat ein eigenes CS
(RC522: GPIO5).

## Aufbau

| Datei         | Aufgabe                                              |
|---------------|------------------------------------------------------|
| `src/hal`     | TFT_eSPI und Encoder an LVGL anbinden                |
| `src/ui`      | Bildschirme; `showResult()` ist die Schnittstelle für die RFID-Logik |
| `src/main.cpp`| Demo-Befehle über die Konsole                        |

LVGL und TFT_eSPI werden komplett über `build_flags` in `platformio.ini`
konfiguriert, es gibt keine `lv_conf.h` und keine `User_Setup.h`.

## Bekannte Grenzen

- Die eingebauten LVGL-Schriften haben keine Umlaute. Für ä/ö/ü wird später
  eine eigene Schrift mit dem LVGL-Font-Converter erzeugt.
- Am echten Encoder prellen die Kontakte. Falls der Zähler springt, braucht
  die ISR eine Entprellung.
