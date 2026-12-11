# Draws docs/system-overview.png and .svg (pip install cairocffi; python3 system-overview.py)
import cairocffi as cairo, math

W, H = 2400, 1560
DONE = (0.18, 0.55, 0.27); PROG = (0.90, 0.55, 0.10); PLAN = (0.55, 0.55, 0.58)
INK = (0.12, 0.13, 0.17); MUTED = (0.38, 0.40, 0.45)

def draw(c):
    c.set_source_rgb(1, 1, 1); c.paint()

    def font(size, bold=False):
        c.select_font_face("DejaVu Sans", 0, 1 if bold else 0); c.set_font_size(size)

    def text(x, y, s, size=20, bold=False, color=INK, center=False):
        font(size, bold); c.set_source_rgb(*color)
        w = c.text_extents(s)[4]
        c.move_to(x - w / 2 if center else x, y); c.show_text(s)

    def rect(x, y, w, h, stroke, fill=(1, 1, 1), lw=3, dash=False, r=10):
        c.new_path()
        c.arc(x + w - r, y + r, r, -math.pi / 2, 0); c.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
        c.arc(x + r, y + h - r, r, math.pi / 2, math.pi); c.arc(x + r, y + r, r, math.pi, 3 * math.pi / 2)
        c.close_path()
        c.set_source_rgb(*fill); c.fill_preserve()
        c.set_source_rgb(*stroke); c.set_line_width(lw)
        c.set_dash([12, 8] if dash else []); c.stroke(); c.set_dash([])

    def block(x, y, w, h, title, lines, state=DONE, fill=(1, 1, 1), tsize=21):
        rect(x, y, w, h, state, fill, dash=(state is PLAN))
        text(x + 14, y + 32, title, tsize, True)
        for i, l in enumerate(lines):
            text(x + 14, y + 62 + i * 25, l, 17, color=MUTED)

    def arrow(x1, y1, x2, y2, color=INK, both=True, lw=3, dash=False, label=None, lpos=0.5, lsize=17):
        c.set_source_rgb(*color); c.set_line_width(lw); c.set_dash([12, 8] if dash else [])
        c.move_to(x1, y1); c.line_to(x2, y2); c.stroke(); c.set_dash([])
        ends = [(x2, y2, x1, y1)] + ([(x1, y1, x2, y2)] if both else [])
        for ax, ay, bx, by in ends:
            a = math.atan2(ay - by, ax - bx)
            c.move_to(ax, ay); c.line_to(ax - 16 * math.cos(a - .4), ay - 16 * math.sin(a - .4))
            c.line_to(ax - 16 * math.cos(a + .4), ay - 16 * math.sin(a + .4)); c.close_path(); c.fill()
        if label:
            mx, my = x1 + (x2 - x1) * lpos, y1 + (y2 - y1) * lpos
            font(lsize); tw = c.text_extents(label)[4]
            c.set_source_rgb(1, 1, 1); c.rectangle(mx - tw / 2 - 6, my - 20, tw + 12, 28); c.fill()
            text(mx, my, label, lsize, color=color, center=True)

    # ---------- title ----------
    text(40, 56, "Smart-Home-Terminal  –  Blockschaltbild des Gesamtsystems", 34, True)
    text(40, 88, "Projektarbeit 4CHELS, HTL St. Pölten  ·  Stand 11.12.2026", 19, color=MUTED)

    # ---------- terminal ----------
    rect(30, 115, 1090, 1300, (0.20, 0.35, 0.60), (0.95, 0.97, 1.0), lw=4, r=16)
    text(55, 158, "Terminal  (mehrere Stück, je Raum eines)", 27, True)

    per = [
        ("Display", ["ILI9341, 2,8\" TFT, 240×320", "SPI (CS 10, DC 9, RST 8)"], DONE, "SPI"),
        ("RFID-Leser", ["RC522, 13,56 MHz", "SPI, gemeinsamer Bus (CS 15)"], DONE, "SPI"),
        ("Bedienung", ["Drehencoder mit Taster", "Tasten Back und Call"], DONE, "GPIO"),
        ("Klimasensor", ["SCD41: CO₂, Temp., Feuchte", "I²C (SDA 1, SCL 2)"], PLAN, "I²C"),
        ("Mikrofon", ["ICS-43434, digital", "I²S1 (41, 42, 47)"], PLAN, "I²S"),
        ("Verstärker + Lautsprecher", ["MAX98357A, Class D", "8 Ω / 2 W, I²S0 (4–7)"], PLAN, "I²S"),
        ("Status-LED", ["grün, GPIO 38"], PLAN, "GPIO"),
    ]
    py0, ph, pg = 190, 118, 22
    for i, (t, l, s, bus) in enumerate(per):
        y = py0 + i * (ph + pg)
        block(60, y, 360, ph, t, l, s)
        arrow(420, y + ph / 2, 560, y + ph / 2, color=s if s is not DONE else INK,
              dash=(s is PLAN), label=bus, lpos=0.5)

    # MCU with firmware modules
    mx, my, mw, mh = 560, 190, 530, 960
    rect(mx, my, mw, mh, DONE, (1, 1, 1), lw=4)
    text(mx + 18, my + 38, "ESP32-S3-WROOM-1-N16R8", 24, True)
    text(mx + 18, my + 66, "16 MB Flash, 8 MB PSRAM, WLAN", 17, color=MUTED)
    text(mx + 18, my + 100, "Firmware terminal (PlatformIO, Arduino)", 19, True)
    mods = [
        ("ui", "Bildschirme (LVGL)", DONE), ("hal", "Display, Encoder, Tasten", DONE),
        ("rfid", "RC522, Selbstheilung", DONE), ("app", "Ablauf Karte → Pi → UI", DONE),
        ("central", "Anfragen, Timeouts", DONE), ("protocol", "MQTT-Nachrichten", DONE),
        ("net", "WLAN, MQTT über TLS", DONE), ("console", "Diagnose, seriell", DONE),
        ("sip / audio", "Anrufe, Sprachnachr.", PLAN), ("sensor", "SCD41 auslesen", PLAN),
    ]
    for i, (n, d, s) in enumerate(mods):
        col, row = i % 2, i // 2
        bx, by = mx + 18 + col * 252, my + 125 + row * 128
        block(bx, by, 238, 108, n, [d], s, (0.97, 0.98, 1.0) if s is DONE else (1, 1, 1), tsize=20)
    text(mx + 18, my + 785, "Tests: 24 Unit-Tests am PC (native),", 17, color=MUTED)
    text(mx + 18, my + 810, "Simulation in Wokwi mit Demo-Server", 17, color=MUTED)
    text(mx + 18, my + 845, "Prototyp: LOLIN32 + Steckbrett,", 17, color=MUTED)
    text(mx + 18, my + 870, "Pinbelegung: docs/hardware.md", 17, color=MUTED)

    # power
    block(60, 1180, 1030, 210, "Versorgung", [], PROG, (1.0, 0.98, 0.95))
    steps = [("USB-C", "5 V / 3 A, ESD-Schutz"), ("PTC + TVS", "Sicherung"),
             ("+5 V", "Verstärker"), ("TSRN 1-0525SM", "getrimmt auf 3,3 V")]
    for i, (t, d) in enumerate(steps):
        bx = 85 + i * 250
        block(bx, 1235, 215, 100, t, [d], PROG, tsize=19)
        if i < 3:
            arrow(bx + 215, 1285, bx + 250, 1285, both=False)
    text(85, 1372, "3,3 V für ESP32-S3, Display, RC522, SCD41, Mikrofon  ·  USB auch zum Flashen (GPIO 19/20)", 17, color=MUTED)

    # ---------- network ----------
    rect(1150, 230, 250, 800, (0.35, 0.35, 0.40), (0.97, 0.97, 0.97), r=30)
    text(1275, 540, "WLAN", 28, True, center=True)
    text(1275, 574, "HTL-WLAN-IoT", 18, color=MUTED, center=True)
    text(1275, 600, "WPA2", 18, color=MUTED, center=True)
    text(1275, 650, "kein Internet-", 16, color=MUTED, center=True)
    text(1275, 672, "zugriff nötig", 16, color=MUTED, center=True)
    text(1275, 270, "MQTT über TLS", 18, True, center=True)
    text(1275, 294, "Port 8883", 17, color=MUTED, center=True)
    text(1275, 860, "SIP 5060", 18, True, color=PROG, center=True)
    text(1275, 884, "RTP 10000–10200", 17, color=PROG, center=True)
    arrow(1090, 310, 1150, 310)
    arrow(1090, 905, 1150, 905, color=PROG, dash=True)

    # ---------- Pi ----------
    rect(1440, 115, 930, 1000, (0.25, 0.50, 0.28), (0.95, 0.98, 0.94), lw=4, r=16)
    text(1465, 158, "Zentrale: Raspberry Pi 400", 27, True)
    text(1465, 188, "Raspberry Pi OS 13 (trixie), bolena.local, nicht aus dem Internet erreichbar", 17, color=MUTED)

    block(1470, 215, 420, 175, "Mosquitto (MQTT-Broker)",
          ["8883: TLS mit eigener CA", "1883: nur localhost", "Passwort + ACL pro Terminal"])
    block(1920, 215, 420, 175, "sht-rfid (Python-Dienst)",
          ["Kartenprüfung, Anlernen", "Sitzungen, Anwesenheit", "Abmeldung abends 22:00"])
    block(1920, 425, 420, 175, "SQLite  rfid.db",
          ["Mitarbeiter, Karten, Terminals", "Sitzungen, Zugriffsprotokoll", "UID nur als HMAC-SHA256"])
    block(1470, 425, 420, 175, "sht-admin (CLI)",
          ["Mitarbeiter, Karten anlernen", "Sitzungen, Protokoll", "install.sh richtet alles ein"])
    arrow(1890, 300, 1920, 300, label=None)
    arrow(2130, 390, 2130, 425)
    arrow(1890, 512, 1920, 512)

    block(1470, 820, 420, 175, "Asterisk 22 (Telefonanlage)",
          ["PJSIP, ein Konto pro Terminal", "G.711, Audio über den Pi", "sht-sip: Konten verwalten"], PROG)
    block(1470, 640, 420, 140, "Wer ist wo?",
          ["Asterisk fragt sht-rfid,", "an welchem Terminal jemand ist"], PLAN)
    block(1920, 640, 420, 140, "Sprachnachrichten",
          ["Aufnahme, Zustellung bei", "nächster Anmeldung"], PLAN)
    block(1920, 820, 420, 110, "Piper (Sprachausgabe)", ["Namen beim Anruf ansagen"], PLAN)
    block(1920, 955, 420, 130, "Sensordaten",
          ["Klimawerte per MQTT,", "speichern und anzeigen"], PLAN)
    arrow(1680, 780, 1680, 820, color=PLAN, dash=True)
    arrow(1890, 875, 1920, 875, color=PLAN, dash=True)
    arrow(1860, 820, 1950, 780, color=PLAN, dash=True)

    # ---------- admin / test ----------
    rect(1440, 1150, 930, 265, (0.40, 0.40, 0.45), (0.98, 0.98, 0.98), lw=3, r=16)
    text(1465, 1192, "Entwicklung und Test", 24, True)
    block(1470, 1215, 280, 175, "Laptop",
          ["VS Code, PlatformIO", "Wokwi-Simulator", "SSH zum Pi"], DONE, tsize=20)
    block(1770, 1215, 280, 175, "Softphones",
          ["Linphone (Laptop,", "Handy) als Test-", "Terminals über SIP"], PROG, tsize=20)
    block(2070, 1215, 270, 175, "GitHub",
          ["smart-home-terminal", "Code und Doku", "keine Geheimnisse"], DONE, tsize=20)
    arrow(1905, 1150, 1905, 1115, color=PROG, dash=True)
    arrow(1610, 1150, 1610, 1115)

    arrow(1400, 310, 1470, 310)
    arrow(1400, 905, 1470, 905, color=PROG, dash=True)

    # ---------- legend ----------
    text(40, 1470, "Legende:", 20, True)
    lx = 160
    for label, col, dash in [("fertig", DONE, False), ("in Arbeit", PROG, False), ("geplant", PLAN, True)]:
        rect(lx, 1450, 50, 28, col, (1, 1, 1), dash=dash, r=6)
        text(lx + 62, 1472, label, 19); lx += 220
    text(820, 1472, "Pfeile: Datenfluss  ·  gestrichelt = geplant / in Arbeit", 19, color=MUTED)
    text(40, 1520, "Alle Terminals sprechen nur über den Pi miteinander. Ohne Verbindung zum Pi wird jede Karte abgelehnt.", 19, color=MUTED)

s = cairo.ImageSurface(cairo.FORMAT_RGB24, W, H); draw(cairo.Context(s)); s.write_to_png("system-overview.png")
v = cairo.SVGSurface("system-overview.svg", W, H); draw(cairo.Context(v)); v.finish()
