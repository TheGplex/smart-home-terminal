#!/usr/bin/env bash
# Installs or updates the Mosquitto configuration and the RFID service.
# Run from the repository:  sudo pi_server/deploy/install.sh
#
# Safe to run any number of times. Existing secrets (pepper, MQTT password),
# configuration and database are never overwritten.

set -euo pipefail

if [[ $EUID -ne 0 ]]; then
    echo "Please run with sudo." >&2
    exit 1
fi

DEPLOY="$(cd "$(dirname "$0")" && pwd)"
PI_SERVER="$(dirname "$DEPLOY")"

step() { echo -e "\n==> $*"; }

step "Packages"
apt-get install -y -q python3-venv mosquitto mosquitto-clients openssl >/dev/null

step "System user sht"
if ! id sht >/dev/null 2>&1; then
    useradd --system --home-dir /var/lib/sht --shell /usr/sbin/nologin sht
fi
install -d -o root -g sht -m 0750 /etc/sht
install -d -o sht -g sht -m 0750 /var/lib/sht

step "Python environment /opt/sht/venv"
install -d -m 0755 /opt/sht
[[ -d /opt/sht/venv ]] || python3 -m venv /opt/sht/venv
/opt/sht/venv/bin/pip install -q --upgrade pip
/opt/sht/venv/bin/pip install -q --upgrade "$PI_SERVER"

step "Secrets"
if [[ ! -f /etc/sht/pepper ]]; then
    openssl rand -hex 32 > /etc/sht/pepper
    echo "New pepper created. Back it up and NEVER change it."
fi
NEW_MQTT_PW=0
if [[ ! -f /etc/sht/mqtt_password ]]; then
    openssl rand -base64 24 > /etc/sht/mqtt_password
    NEW_MQTT_PW=1
fi
chown root:sht /etc/sht/pepper /etc/sht/mqtt_password
chmod 0640 /etc/sht/pepper /etc/sht/mqtt_password

step "Configuration"
if [[ ! -f /etc/sht/rfid_service.toml ]]; then
    install -o root -g sht -m 0640 "$DEPLOY/rfid_service.toml.example" /etc/sht/rfid_service.toml
fi

step "Mosquitto"
touch /etc/mosquitto/passwd
chown mosquitto: /etc/mosquitto/passwd
chmod 0600 /etc/mosquitto/passwd
if [[ $NEW_MQTT_PW -eq 1 ]] || ! grep -q '^server:' /etc/mosquitto/passwd; then
    # The service logs in as "server" with the random password.
    mosquitto_passwd -b /etc/mosquitto/passwd server "$(cat /etc/sht/mqtt_password)"
    echo "MQTT user server set to a new random password."
fi
"$DEPLOY/make-certs.sh"
install -m 0644 "$PI_SERVER/mosquitto/sht.conf" /etc/mosquitto/conf.d/sht.conf
install -m 0600 "$PI_SERVER/mosquitto/acl" /etc/mosquitto/acl
chown mosquitto: /etc/mosquitto/passwd /etc/mosquitto/acl
chmod 0600 /etc/mosquitto/passwd
systemctl enable -q mosquitto
systemctl restart mosquitto

step "Database"
sudo -u sht env SHT_CONFIG=/etc/sht/rfid_service.toml \
    /opt/sht/venv/bin/python -c "from rfid_service import config, db; db.Database(config.load().db_path, config.load().pepper).close()"

step "Service sht-rfid"
install -m 0644 "$DEPLOY/sht-rfid.service" /etc/systemd/system/sht-rfid.service
install -m 0755 "$DEPLOY/sht-admin" /usr/local/bin/sht-admin
systemctl daemon-reload
systemctl enable -q sht-rfid
systemctl restart sht-rfid
sleep 2
systemctl --no-pager --lines=5 status sht-rfid

echo -e "\nDone. Administration: sht-admin --help"
echo "Terminals connect via TLS on port 8883."
echo "CA certificate for the terminals: sudo $DEPLOY/ca-header.sh > ~/mqtt_ca.h"
