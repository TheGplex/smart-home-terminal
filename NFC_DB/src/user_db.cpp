#include "user_db.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <esp_random.h>
#include <mbedtls/md.h>

namespace user_db {

namespace {

constexpr const char* DB_FILE = "/users.json";
constexpr const char* SALT_FILE = "/salt.bin";
constexpr size_t SALT_LEN = 16;

uint8_t salt[SALT_LEN];

String hashUid(const card_reader::Uid& uid) {
  uint8_t in[SALT_LEN + card_reader::MAX_UID_LEN];
  memcpy(in, salt, SALT_LEN);
  memcpy(in + SALT_LEN, uid.bytes, uid.len);

  uint8_t out[32];
  mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), in, SALT_LEN + uid.len, out);

  char hex[65];
  for (int i = 0; i < 32; i++) {
    snprintf(hex + 2 * i, 3, "%02x", out[i]);
  }
  return String(hex);
}

bool loadSalt() {
  if (LittleFS.exists(SALT_FILE)) {
    File f = LittleFS.open(SALT_FILE, "r");
    bool ok = f && f.size() == SALT_LEN && f.read(salt, SALT_LEN) == SALT_LEN;
    if (f) f.close();
    if (ok) return true;
  }

  esp_fill_random(salt, SALT_LEN);
  File w = LittleFS.open(SALT_FILE, "w");
  if (!w) return false;
  bool ok = w.write(salt, SALT_LEN) == SALT_LEN;
  w.close();
  return ok;
}

// Lädt die Datenbank. Fehlt die Datei oder ist sie kaputt, gibt es ein leeres Array.
void load(JsonDocument& doc) {
  File f;
  if (LittleFS.exists(DB_FILE)) f = LittleFS.open(DB_FILE, "r");
  if (f) {
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (!err && doc.is<JsonArray>()) return;
  }
  doc.to<JsonArray>();
}

bool save(const JsonDocument& doc) {
  // Erst in eine Temporärdatei schreiben, dann umbenennen: Ein Stromausfall
  // während des Schreibens zerstört so nicht die bestehende Datenbank.
  const char* tmp = "/users.tmp";
  File f = LittleFS.open(tmp, "w");
  if (!f) return false;
  bool ok = serializeJson(doc, f) > 0;
  f.close();
  if (!ok) return false;
  if (LittleFS.exists(DB_FILE)) LittleFS.remove(DB_FILE);
  return LittleFS.rename(tmp, DB_FILE);
}

}  // namespace

bool begin() {
  if (!LittleFS.begin(true)) return false;
  return loadSalt();
}

bool verify(const card_reader::Uid& uid, User& user) {
  JsonDocument doc;
  load(doc);
  String h = hashUid(uid);
  for (JsonObject u : doc.as<JsonArray>()) {
    if (h == u["hash"].as<const char*>()) {
      user.name = u["name"].as<const char*>();
      user.role = u["role"].as<const char*>();
      return true;
    }
  }
  return false;
}

EnrollResult enroll(const card_reader::Uid& uid, const String& name, const String& role) {
  JsonDocument doc;
  load(doc);
  JsonArray arr = doc.as<JsonArray>();
  String h = hashUid(uid);

  for (JsonObject u : arr) {
    if (h == u["hash"].as<const char*>()) return EnrollResult::AlreadyEnrolled;
    if (name.equalsIgnoreCase(u["name"].as<const char*>())) return EnrollResult::NameTaken;
  }

  JsonObject u = arr.add<JsonObject>();
  u["name"] = name;
  u["role"] = role;
  u["hash"] = h;
  return save(doc) ? EnrollResult::Ok : EnrollResult::StorageError;
}

bool remove(const String& name) {
  JsonDocument doc;
  load(doc);
  JsonArray arr = doc.as<JsonArray>();
  for (size_t i = 0; i < arr.size(); i++) {
    if (name.equalsIgnoreCase(arr[i]["name"].as<const char*>())) {
      arr.remove(i);
      return save(doc);
    }
  }
  return false;
}

size_t forEach(void (*fn)(const User&)) {
  JsonDocument doc;
  load(doc);
  size_t n = 0;
  for (JsonObject u : doc.as<JsonArray>()) {
    fn({u["name"].as<const char*>(), u["role"].as<const char*>()});
    n++;
  }
  return n;
}

void wipe() {
  if (LittleFS.exists(DB_FILE)) LittleFS.remove(DB_FILE);
}

}  // namespace user_db
