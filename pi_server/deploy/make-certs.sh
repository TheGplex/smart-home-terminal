#!/usr/bin/env bash
# Private CA and TLS certificate for the MQTT broker.
#
#   sudo make-certs.sh          creates a missing CA and server certificate
#   sudo make-certs.sh --renew  reissues the server certificate,
#                               e.g. when the Pi got a new IP address
#
# --renew keeps the CA. Terminals trust only this CA, so a new server
# certificate does not require reflashing them.
# If the CA is deleted, all terminals have to be reflashed.

set -euo pipefail

if [[ $EUID -ne 0 ]]; then
    echo "Please run with sudo." >&2
    exit 1
fi

CA_DIR=/etc/sht/tls                 # CA key: root only
SRV_DIR=/etc/mosquitto/certs        # server certificate: readable by Mosquitto
RENEW=0
[[ "${1:-}" == "--renew" ]] && RENEW=1

install -d -o root -g root -m 0700 "$CA_DIR"
install -d -m 0755 "$SRV_DIR"

if [[ ! -f "$CA_DIR/ca.key" ]]; then
    echo "Creating CA ..."
    openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes \
        -keyout "$CA_DIR/ca.key" -out "$CA_DIR/ca.crt" -days 3650 \
        -subj "/CN=Smart-Home-Terminal CA" \
        -addext "basicConstraints=critical,CA:TRUE" \
        -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
    chmod 0600 "$CA_DIR/ca.key"
    chmod 0644 "$CA_DIR/ca.crt"
    RENEW=1
fi

if [[ $RENEW -eq 1 || ! -f "$SRV_DIR/server.crt" ]]; then
    HOST="$(hostname)"
    SAN="DNS:$HOST.local,DNS:$HOST,DNS:localhost,IP:127.0.0.1"
    for ip in $(hostname -I); do
        # IPv4 only. The IP is also added as a DNS entry because the ESP32's
        # mbedTLS ignores IP entries when checking the host name. Needed when
        # a terminal uses the IP instead of a name as MQTT_HOST.
        [[ "$ip" == *:* ]] || SAN+=",IP:$ip,DNS:$ip"
    done

    echo "Creating server certificate for $SAN ..."
    TMP="$(mktemp -d)"
    trap 'rm -rf "$TMP"' EXIT
    openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes \
        -keyout "$TMP/server.key" -out "$TMP/server.csr" -subj "/CN=$HOST.local" 2>/dev/null
    printf 'subjectAltName=%s\nbasicConstraints=CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=serverAuth\n' \
        "$SAN" > "$TMP/ext.cnf"
    openssl x509 -req -in "$TMP/server.csr" -CA "$CA_DIR/ca.crt" -CAkey "$CA_DIR/ca.key" \
        -CAcreateserial -CAserial "$CA_DIR/ca.srl" -out "$TMP/server.crt" -days 825 \
        -extfile "$TMP/ext.cnf" 2>/dev/null

    install -o mosquitto -g mosquitto -m 0600 "$TMP/server.key" "$SRV_DIR/server.key"
    install -m 0644 "$TMP/server.crt" "$SRV_DIR/server.crt"
    echo "Server certificate valid until $(openssl x509 -enddate -noout -in "$SRV_DIR/server.crt" | cut -d= -f2)."
fi
