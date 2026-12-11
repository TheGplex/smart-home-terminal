#pragma once

#include <stddef.h>
#include <stdint.h>

#include "protocol.h"

// Client for the central server on the Pi: card checks, logout and the
// presence list. Non-blocking: requests are sent at once, the answer (or a
// timeout after 3 s) arrives later through the callbacks. The UI keeps
// running in the meantime.
//
// The network is behind Transport, so the same code runs with MQTT on the
// terminal, with the demo server in Wokwi and in the PC tests.
namespace central {

class Transport {
 public:
  virtual ~Transport() = default;
  virtual bool connected() = 0;
  virtual bool publish(const char* topic, const char* payload) = 0;
  virtual const char* terminalId() = 0;
};

enum class CardOutcome { LoggedIn, LoggedOut, Enrolled, Denied, Error, Timeout, Offline };

struct CardEvent {
  CardOutcome outcome;
  const char* name;    // LoggedIn, LoggedOut, Enrolled
  const char* role;
  const char* reason;  // Denied, Error
};

struct LogoutEvent {
  int employeeId;
  bool ok;
  const char* reason;  // when not ok
};

using CardCallback = void (*)(const CardEvent& event);
using LogoutCallback = void (*)(const LogoutEvent& event);
using PresenceCallback = void (*)(const protocol::PresenceList& list);

class Client {
 public:
  static constexpr uint32_t TIMEOUT_MS = 3000;

  explicit Client(Transport& transport) : transport_(transport) {}

  void onCard(CardCallback cb) { cardCb_ = cb; }
  void onLogout(LogoutCallback cb) { logoutCb_ = cb; }
  void onPresence(PresenceCallback cb) { presenceCb_ = cb; }

  // Starts a card check. Returns false while another check is open
  // (the card is then ignored). Offline is reported at once.
  bool checkCard(const char* uidHex, uint32_t nowMs);

  // Logs a person out at this terminal. Returns false while another
  // logout is open.
  bool logout(int employeeId, uint32_t nowMs);

  // Feed every received MQTT message in here.
  void handleMessage(const char* topic, const uint8_t* payload, size_t len);

  // Call regularly: reports timeouts.
  void poll(uint32_t nowMs);

  bool cardPending() const { return cardReq_ != 0; }
  bool hasPresence() const { return hasPresence_; }
  const protocol::PresenceList& presence() const { return presence_; }

 private:
  uint32_t nextRequest();
  void finishCard(const CardEvent& event);
  void finishLogout(bool ok, const char* reason);

  Transport& transport_;
  CardCallback cardCb_ = nullptr;
  LogoutCallback logoutCb_ = nullptr;
  PresenceCallback presenceCb_ = nullptr;

  uint32_t nextReq_ = 1;
  uint32_t cardReq_ = 0;  // 0 = none open
  uint32_t cardSince_ = 0;
  uint32_t logoutReq_ = 0;
  uint32_t logoutSince_ = 0;
  int logoutEmployee_ = 0;

  bool hasPresence_ = false;
  protocol::PresenceList presence_{};
};

}  // namespace central
