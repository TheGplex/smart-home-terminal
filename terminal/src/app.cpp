#include "app.h"

#include <Arduino.h>
#include <string.h>

#include "hal.h"
#include "ui.h"

namespace app {

namespace {

central::Transport* transport = nullptr;
central::Client* central_ = nullptr;

const protocol::Person* findPerson(int id) {
  const protocol::PresenceList& list = central_->presence();
  for (size_t i = 0; i < list.count; i++) {
    if (list.people[i].id == id) return &list.people[i];
  }
  return nullptr;
}

// ---------- results from the central server ----------

void onCard(const central::CardEvent& e) {
  switch (e.outcome) {
    case central::CardOutcome::LoggedIn:
      Serial.printf("LOGGED IN: Welcome, %s (%s)\r\n", e.name, e.role);
      ui::showResult(ui::Result::Granted, e.name);
      break;
    case central::CardOutcome::LoggedOut:
      Serial.printf("LOGGED OUT: Goodbye, %s\r\n", e.name);
      ui::showResult(ui::Result::LoggedOut, e.name);
      break;
    case central::CardOutcome::Enrolled:
      Serial.printf("ENROLLED: card now belongs to %s (%s)\r\n", e.name, e.role);
      ui::showResult(ui::Result::Enrolled, e.name);
      break;
    case central::CardOutcome::Denied:
      // The reason is for debugging only; the display just says "denied".
      Serial.printf("DENIED (%s)\r\n", e.reason);
      ui::showResult(ui::Result::Denied);
      break;
    case central::CardOutcome::Error:
      Serial.printf("ERROR from the Pi: %s\r\n", e.reason);
      ui::showResult(ui::Result::Failed, "Server error");
      break;
    case central::CardOutcome::Timeout:
      Serial.println("DENIED: no response from the Pi");
      ui::showResult(ui::Result::Offline);
      break;
    case central::CardOutcome::Offline:
      Serial.println("DENIED: no connection to the Pi");
      ui::showResult(ui::Result::Offline);
      break;
  }
}

void onLogoutDone(const central::LogoutEvent& e) {
  const protocol::Person* p = findPerson(e.employeeId);
  const char* name = p ? p->name : "";
  if (e.ok) {
    Serial.printf("Logged out: %s\r\n", name);
    ui::showResult(ui::Result::LoggedOut, name);
  } else {
    Serial.printf("Not logged out: %s\r\n", e.reason);
    ui::showResult(ui::Result::Failed, "Logout failed");
  }
}

void onPresence(const protocol::PresenceList& list) {
  static ui::Person people[protocol::MAX_PEOPLE];
  const char* me = transport->terminalId();
  for (size_t i = 0; i < list.count; i++) {
    const protocol::Person& p = list.people[i];
    people[i] = {p.id, p.name, p.online, p.online && strcmp(p.terminal, me) == 0, p.place};
  }
  ui::setPeople(people, list.count);
}

// ---------- actions from the user interface ----------

void onUiLogout(int employeeId) {
  requestLogout(employeeId);
}

void onUiCall(int employeeId) {
  Serial.printf("Call to %d requested (SIP not implemented yet)\r\n", employeeId);
}

void onUiHangup() {
  Serial.println("Hung up");
}

void onUiVoice(int employeeId, ui::VoiceAction action) {
  const char* what = action == ui::VoiceAction::Start  ? "recording started"
                     : action == ui::VoiceAction::Send ? "sent"
                                                       : "cancelled";
  Serial.printf("Voice message to %d: %s (not implemented yet)\r\n", employeeId, what);
}

void onUiBrightness(uint8_t percent) {
  hal::setBrightness(percent);
}

}  // namespace

void begin(central::Transport& t) {
  transport = &t;
  static central::Client client(t);
  central_ = &client;
  central_->onCard(onCard);
  central_->onLogout(onLogoutDone);
  central_->onPresence(onPresence);

  ui::onLogout(onUiLogout);
  ui::onCall(onUiCall);
  ui::onHangup(onUiHangup);
  ui::onVoice(onUiVoice);
  ui::onBrightness(onUiBrightness);
}

void handleMessage(const char* topic, const uint8_t* payload, size_t len) {
  central_->handleMessage(topic, payload, len);
}

void presentCard(const char* uidHex) {
  // A second card while the first is still being checked is ignored.
  if (!central_->checkCard(uidHex, millis())) Serial.println("Busy, card ignored.");
}

void requestLogout(int employeeId) {
  if (!central_->logout(employeeId, millis())) Serial.println("Logout already in progress.");
}

void loop(uint32_t nowMs) {
  central_->poll(nowMs);

  switch (hal::takeButton()) {
    case hal::Button::Back: ui::back(); break;
    case hal::Button::Call: ui::callKey(); break;
    case hal::Button::None: break;
  }
}

const central::Client& client() {
  return *central_;
}

}  // namespace app
