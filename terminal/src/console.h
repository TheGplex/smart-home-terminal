#pragma once

// Serial console (115200 baud) with registered commands.
// Reads line by line with echo, also in the Wokwi terminal.
namespace console {

// args: everything after the command name, trimmed ("" if none).
using Handler = void (*)(const char* args);

// usage is shown in the help, e.g. "logout ID".
void add(const char* name, const char* usage, const char* help, Handler handler);

void printHelp();

// Call regularly.
void loop();

}  // namespace console
