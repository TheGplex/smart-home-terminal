#!/usr/bin/env bash
# Prints the CA certificate as a C header for the terminal (include/mqtt_ca.h).
#   sudo pi_server/deploy/ca-header.sh > ~/mqtt_ca.h
# Then on the laptop, in the NFC_DB folder:
#   scp <user>@<pi>.local:mqtt_ca.h include/mqtt_ca.h
# The CA certificate is not secret, but only valid for this Pi.

set -euo pipefail
CA=/etc/sht/tls/ca.crt

if [[ ! -r "$CA" ]]; then
    echo "$CA not readable. Run with sudo, or run install.sh first." >&2
    exit 1
fi

# Plain string literals instead of a raw string: the GCC of the ESP32
# toolchain cannot handle a multi-line raw string inside #define.
echo '#pragma once'
echo '#define MQTT_CA_CERT \'
sed -n '/-----BEGIN/,/-----END/p' "$CA" | tr -d '\r' | sed 's/.*/  "&\\n" \\/'
echo '  ""'
