#!/usr/bin/env bash
# Gibt das CA-Zertifikat als C-Header für das Terminal aus (include/mqtt_ca.h).
#   sudo pi_server/deploy/ca-header.sh > ~/mqtt_ca.h
# Danach am Laptop im Ordner NFC_DB:
#   scp gabriel@bolena.local:mqtt_ca.h include/mqtt_ca.h
# Das CA-Zertifikat ist nicht geheim, aber nur für diesen Pi gültig.

set -euo pipefail
CA=/etc/sht/tls/ca.crt

if [[ ! -r "$CA" ]]; then
    echo "$CA nicht lesbar. Mit sudo ausfuehren bzw. erst install.sh laufen lassen." >&2
    exit 1
fi

# Normale String-Literale statt eines Raw-Strings: Ein Raw-String über mehrere
# Zeilen in #define kann der GCC der ESP32-Toolchain nicht.
echo '#pragma once'
echo '#define MQTT_CA_CERT \'
sed -n '/-----BEGIN/,/-----END/p' "$CA" | tr -d '\r' | sed 's/.*/  "&\\n" \\/'
echo '  ""'
