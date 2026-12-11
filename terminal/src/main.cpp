// terminal: firmware of the Smart Home Terminal.
//
// Card reader, display and connection to the central server on the Pi in one
// firmware. The parts live in lib/ (see README); this file only wires them up.
//
// Build environments (platformio.ini):
//   lolin32  - prototype with LOLIN32, RC522 and display, talks to the Pi
//   esp32s3  - final terminal pins (ESP32-S3), talks to the Pi
//   wokwi    - simulator: no card reader, a demo server stands in for the Pi

#include <Arduino.h>

#include "app.h"
#include "console.h"
#include "hal.h"
#include "ui.h"

#ifdef SHT_DEMO
#include "demo_server.h"
#else
#include "card_reader.h"
#include "net.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "include/secrets.h missing: copy include/secrets.example.h and fill it in"
#endif
// The Pi's CA certificate, generated on the Pi with ca-header.sh (see README).
#if __has_include("mqtt_ca.h")
#include "mqtt_ca.h"
#endif
#ifndef MQTT_CA_CERT
#error "include/mqtt_ca.h missing: run ca-header.sh on the Pi and fetch it with scp (see README)"
#endif
#endif

namespace {

constexpr uint32_t STATUS_MS = 1000;
uint32_t lastStatus = 0;

#ifdef SHT_DEMO
demo::Server transport("terminal1", "Entrance");
#else
net::MqttTransport transport;
bool readerOk = false;
#endif

// ---------- status line and status screen ----------

void updateStatus() {
  char buf[48];
  bool up = transport.connected();
  snprintf(buf, sizeof(buf), "%s  |  %s", transport.terminalId(), up ? "connected" : "offline");
  ui::setStatus(buf);
  ui::setInfo(ui::Info::Terminal, transport.terminalId());
  ui::setInfo(ui::Info::Mqtt, up ? "connected" : "not connected");
#ifdef SHT_DEMO
  ui::setInfo(ui::Info::Wlan, "demo");
  ui::setInfo(ui::Info::Reader, "demo (console)");
#else
  if (transport.wifiConnected()) {
    snprintf(buf, sizeof(buf), "%d dBm", transport.rssi());
    ui::setInfo(ui::Info::Wlan, buf);
  } else {
    ui::setInfo(ui::Info::Wlan, "not connected");
  }
  ui::setInfo(ui::Info::Reader, card_reader::healthy() ? "ok" : "no response");
#endif
}

// ---------- console commands ----------

void cmdHelp(const char*) { console::printHelp(); }

void cmdPresence(const char*) {
  const central::Client& c = app::client();
  if (!c.hasPresence()) {
    Serial.println("No presence list from the Pi yet.");
    return;
  }
  const protocol::PresenceList& list = c.presence();
  for (size_t i = 0; i < list.count; i++) {
    const protocol::Person& p = list.people[i];
    bool here = p.online && strcmp(p.terminal, transport.terminalId()) == 0;
    Serial.printf("  %3d  %-20s %s%s\r\n", p.id, p.name, p.online ? p.place : "offline",
                  here ? " (here)" : "");
  }
}

void cmdLogout(const char* args) {
  int id = atoi(args);
  if (id <= 0) {
    Serial.println("Usage: logout ID (see 'presence' for the ID)");
    return;
  }
  app::requestLogout(id);
}

#ifdef SHT_DEMO
void cmdCard(const char* args) {
  const char* uid = transport.uidFor(args);
  if (!uid) {
    Serial.println("Unknown name. Try: Gabriel, Reinhard, Mia, Jonas");
    return;
  }
  app::presentCard(uid);
}
void cmdDeny(const char*) { app::presentCard(demo::Server::UNKNOWN_UID); }
void cmdOnline(const char* args) {
  if (!transport.setElsewhere(args, true)) Serial.println("Unknown name.");
}
void cmdAway(const char* args) {
  if (!transport.setElsewhere(args, false)) Serial.println("Unknown name.");
}
void cmdNet(const char* args) {
  transport.setConnected(strcmp(args, "off") != 0);
}
void cmdStatus(const char*) {
  Serial.printf("Demo server: %s\r\n", transport.connected() ? "connected" : "disconnected");
}
#else
void cmdStatus(const char*) {
  transport.printStatus();
  Serial.printf("Reader:   %s (0x%02X)\r\n", card_reader::healthy() ? "ok" : "no response",
                card_reader::version());
}
void cmdReader(const char*) {
  Serial.printf("RC522 version before: 0x%02X\r\n", card_reader::version());
  card_reader::reinit();
  Serial.printf("RC522 version after restart: 0x%02X (%s)\r\n", card_reader::version(),
                card_reader::healthy() ? "ok" : "no response");
}
#endif

void registerCommands() {
  console::add("status", "status", "connection and reader", cmdStatus);
  console::add("presence", "presence", "who is logged in where", cmdPresence);
  console::add("logout", "logout ID", "log a person out at this terminal", cmdLogout);
#ifdef SHT_DEMO
  console::add("card", "card NAME", "present the card of a demo person", cmdCard);
  console::add("deny", "deny", "present an unknown card", cmdDeny);
  console::add("online", "online NAME", "person logs in at another terminal", cmdOnline);
  console::add("away", "away NAME", "person goes offline", cmdAway);
  console::add("net", "net on|off", "connection to the demo server", cmdNet);
#else
  console::add("reader", "reader", "check and restart the RC522", cmdReader);
#endif
  console::add("help", "help", "this help", cmdHelp);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);

  // The display starts the shared SPI bus; the RC522 joins it afterwards.
  hal::begin();
  ui::begin();
  app::begin(transport);
  registerCommands();

#ifdef SHT_DEMO
  transport.setHandler(app::handleMessage);
  transport.publishPresence();
  Serial.println("terminal ready (demo server, no card reader). Type 'help'.");
#else
  readerOk = card_reader::begin({TFT_SCLK, TFT_MISO, TFT_MOSI, RC522_SS, RC522_RST});
  Serial.printf(readerOk ? "RC522 ready (version 0x%02X).\r\n"
                         : "RC522 not responding (version 0x%02X), check the wiring.\r\n",
                card_reader::version());

  net::Config config{WIFI_SSID, WIFI_PASSWORD, MQTT_HOST, MQTT_PORT,
                     MQTT_USER, MQTT_PASSWORD, MQTT_CA_CERT};
  transport.begin(config, app::handleMessage);
  Serial.printf("Terminal %s, connecting to WLAN ...\r\n", transport.terminalId());
#endif
  updateStatus();
}

void loop() {
  uint32_t now = millis();

  hal::loop();
  transport.loop();
  app::loop(now);
  console::loop();

#ifndef SHT_DEMO
  card_reader::maintain(now);
  card_reader::Uid uid;
  if (card_reader::poll(uid)) {
    char hex[card_reader::HEX_LEN];
    card_reader::toHex(uid, hex, sizeof(hex));
    app::presentCard(hex);
  }
#endif

  if (now - lastStatus >= STATUS_MS) {
    lastStatus = now;
    updateStatus();
  }
}
