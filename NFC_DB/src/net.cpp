#include "net.h"

#include <ESPmDNS.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "include/secrets.h fehlt: include/secrets.example.h kopieren und ausfuellen"
#endif

// CA-Zertifikat des Pi, wird auf dem Pi erzeugt und per scp geholt
// (siehe README). Alternativ darf MQTT_CA_CERT auch in secrets.h stehen.
#if __has_include("mqtt_ca.h")
#include "mqtt_ca.h"
#endif

#ifndef MQTT_CA_CERT
#error "include/mqtt_ca.h fehlt: auf dem Pi ca-header.sh ausfuehren und per scp holen (siehe README)"
#endif

namespace net {

namespace {

constexpr unsigned long MQTT_RETRY_MS = 5000;
constexpr uint32_t MDNS_TIMEOUT_MS = 2000;
// Ohne Begrenzung wartet der TLS-Handshake bis zu 120 s, wenn der Pi hängt.
constexpr unsigned long TLS_HANDSHAKE_TIMEOUT_S = 5;

// Verbindung nur über TLS. Der Pi muss ein Zertifikat der eigenen CA für
// MQTT_HOST vorweisen, sonst kommt keine Verbindung zustande.
//
// Warum die eigene Klasse: PubSubClient verbindet per IP, weil wir den Namen
// selbst per mDNS auflösen. Arduino-ESP32 2.x setzt bei einer Verbindung per
// IP als Hostnamen für die Zertifikatsprüfung aber nicht die IP ein, sondern
// den Text des CA-Zertifikats, und die Prüfung scheitert immer. Hier wird
// stattdessen MQTT_HOST übergeben, der im Zertifikat des Pi steht.
class BrokerClient : public WiFiClientSecure {
 public:
  using WiFiClientSecure::connect;
  int connect(IPAddress ip, uint16_t port) override {
    return WiFiClientSecure::connect(ip, port, MQTT_HOST, MQTT_CA_CERT, nullptr, nullptr);
  }
};

BrokerClient wifiClient;
PubSubClient mqtt(wifiClient);
MessageHandler handler = nullptr;
String responseTopic;
unsigned long lastAttempt = 0;
bool attempted = false;
bool mdnsStarted = false;
bool wasWifiConnected = false;

void onMessage(char* topic, byte* payload, unsigned int len) {
  if (handler) handler(topic, payload, len);
}

// Löst MQTT_HOST auf. ".local"-Namen gehen über mDNS, weil der normale
// DNS-Resolver des ESP32 sie nicht kennt.
bool resolveBroker(IPAddress& ip) {
  String host = MQTT_HOST;
  if (host.endsWith(".local")) {
    if (!mdnsStarted) mdnsStarted = MDNS.begin(MQTT_USER);
    ip = MDNS.queryHost(host.substring(0, host.length() - 6), MDNS_TIMEOUT_MS);
    // 0.0.0.0 = nicht gefunden. Vergleich über den String, weil sich die
    // IPAddress-Operatoren zwischen Arduino-Core 2.x und 3.x unterscheiden.
    return ip.toString() != "0.0.0.0";
  }
  return WiFi.hostByName(MQTT_HOST, ip) == 1;
}

void connectMqtt() {
  IPAddress ip;
  if (!resolveBroker(ip)) {
    Serial.printf("Broker %s nicht gefunden.\n", MQTT_HOST);
    return;
  }
  mqtt.setServer(ip, MQTT_PORT);

  String clientId = String("sht-") + MQTT_USER;
  if (mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD)) {
    mqtt.subscribe(responseTopic.c_str(), 1);
    mqtt.subscribe("sht/presence", 1);
    Serial.printf("MQTT verbunden mit %s (%s), TLS.\n", MQTT_HOST, ip.toString().c_str());
  } else {
    // -2 = TCP/TLS gescheitert (falsche CA, falscher Port, Pi nicht erreichbar)
    //  4/5 = Benutzer oder Passwort falsch / nicht berechtigt
    char err[96] = "";
    wifiClient.lastError(err, sizeof(err));
    Serial.printf("MQTT-Verbindung fehlgeschlagen (Status %d%s%s).\n", mqtt.state(),
                  err[0] ? ", TLS: " : "", err);
  }
}

}  // namespace

void begin(MessageHandler h) {
  handler = h;
  // Alle Antworten an dieses Terminal (rfid, session, ...)
  responseTopic = String("sht/terminal/") + MQTT_USER + "/+/response";

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  wifiClient.setCACert(MQTT_CA_CERT);
  wifiClient.setHandshakeTimeout(TLS_HANDSHAKE_TIMEOUT_S);

  mqtt.setCallback(onMessage);
  // Die Anwesenheitsliste enthält alle Mitarbeiter, daher großzügig.
  mqtt.setBufferSize(4096);
  mqtt.setKeepAlive(15);
}

void loop() {
  bool wifiUp = WiFi.status() == WL_CONNECTED;
  if (wifiUp != wasWifiConnected) {
    wasWifiConnected = wifiUp;
    if (wifiUp) {
      Serial.printf("WLAN verbunden, IP %s.\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.println("WLAN getrennt.");
    }
  }
  if (!wifiUp) return;

  if (!mqtt.connected()) {
    if (!attempted || millis() - lastAttempt >= MQTT_RETRY_MS) {
      attempted = true;
      lastAttempt = millis();
      connectMqtt();
    }
    return;
  }
  mqtt.loop();
}

bool connected() {
  return mqtt.connected();
}

bool publish(const char* topic, const char* payload) {
  return mqtt.publish(topic, payload);
}

const char* terminalId() {
  return MQTT_USER;
}

void printStatus() {
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("WLAN:     %s, IP %s, Signal %d dBm\n", WIFI_SSID,
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    Serial.printf("WLAN:     nicht verbunden (%s)\n", WIFI_SSID);
  }
  Serial.printf("MQTT:     %s, Broker %s:%d (TLS)\n", mqtt.connected() ? "verbunden" : "getrennt",
                MQTT_HOST, MQTT_PORT);
  Serial.printf("Terminal: %s\n", MQTT_USER);
}

}  // namespace net
