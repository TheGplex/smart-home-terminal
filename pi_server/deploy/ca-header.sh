#!/usr/bin/env bash
# Gibt das CA-Zertifikat als C-Definition für include/secrets.h des Terminals aus.
#   sudo pi_server/deploy/ca-header.sh
# Das CA-Zertifikat ist nicht geheim, aber nur für diesen Pi gültig.

set -euo pipefail
CA=/etc/sht/tls/ca.crt

if [[ ! -r "$CA" ]]; then
    echo "$CA nicht lesbar. Mit sudo ausfuehren bzw. erst install.sh laufen lassen." >&2
    exit 1
fi

echo '#define MQTT_CA_CERT R"PEM('
cat "$CA"
echo ')PEM"'
