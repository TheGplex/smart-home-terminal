#include "console.h"

#include <Arduino.h>

namespace console {

namespace {

constexpr size_t MAX_COMMANDS = 16;
constexpr size_t MAX_LINE = 64;

struct Command {
  const char* name;
  const char* usage;
  const char* help;
  Handler handler;
};

Command commands[MAX_COMMANDS];
size_t commandCount = 0;
char line[MAX_LINE + 1];
size_t lineLen = 0;

void run(char* text) {
  while (*text == ' ') text++;
  char* args = strchr(text, ' ');
  if (args) {
    *args++ = 0;
    while (*args == ' ') args++;
  } else {
    args = text + strlen(text);
  }
  for (char* end = args + strlen(args); end > args && end[-1] == ' ';) *--end = 0;

  for (size_t i = 0; i < commandCount; i++) {
    if (strcmp(commands[i].name, text) == 0) {
      commands[i].handler(args);
      return;
    }
  }
  printHelp();
}

}  // namespace

void add(const char* name, const char* usage, const char* help, Handler handler) {
  if (commandCount < MAX_COMMANDS) commands[commandCount++] = {name, usage, help, handler};
}

void printHelp() {
  Serial.println("Commands:");
  for (size_t i = 0; i < commandCount; i++) {
    Serial.printf("  %-16s %s\r\n", commands[i].usage, commands[i].help);
  }
}

void loop() {
  // The Wokwi terminal sends every character separately and does not show
  // what is typed, so echo and line endings are handled here.
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (lineLen > 0) {
        Serial.println();
        line[lineLen] = 0;
        lineLen = 0;
        run(line);
      }
    } else if (c == '\b' || c == 127) {  // backspace
      if (lineLen > 0) {
        lineLen--;
        Serial.print("\b \b");
      }
    } else if (lineLen < MAX_LINE) {
      line[lineLen++] = c;
      Serial.print(c);
    }
  }
}

}  // namespace console
