#!/usr/bin/env bash
# Eigene CA und TLS-Zertifikat für den MQTT-Broker.
#
#   sudo make-certs.sh          legt fehlende CA und Server-Zertifikat an
#   sudo make-certs.sh --renew  stellt das Server-Zertifikat neu aus,
#                               z. B. wenn der Pi eine neue IP hat
#
# Die CA bleibt bei --renew gleich. Die Terminals vertrauen nur dieser CA,
# ein neues Server-Zertifikat braucht also kein neues Flashen.
# Wird die CA gelöscht, müssen alle Terminals neu geflasht werden.

set -euo pipefail

if [[ $EUID -ne 0 ]]; then
    echo "Bitte mit sudo ausfuehren." >&2
    exit 1
fi

CA_DIR=/etc/sht/tls                 # CA-Schlüssel: nur root
SRV_DIR=/etc/mosquitto/certs        # Server-Zertifikat: für Mosquitto lesbar
RENEW=0
[[ "${1:-}" == "--renew" ]] && RENEW=1

install -d -o root -g root -m 0700 "$CA_DIR"
install -d -m 0755 "$SRV_DIR"

if [[ ! -f "$CA_DIR/ca.key" ]]; then
    echo "Erzeuge CA ..."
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
        # nur IPv4. Die IP zusätzlich als DNS-Eintrag, weil die mbedTLS-Version
        # des ESP32 IP-Einträge bei der Hostnamenprüfung nicht kennt. Nötig,
        # wenn ein Terminal MQTT_HOST als IP statt als Namen eingetragen hat.
        [[ "$ip" == *:* ]] || SAN+=",IP:$ip,DNS:$ip"
    done

    echo "Erzeuge Server-Zertifikat fuer $SAN ..."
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
    echo "Server-Zertifikat gueltig bis $(openssl x509 -enddate -noout -in "$SRV_DIR/server.crt" | cut -d= -f2)."
fi
