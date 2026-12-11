#!/usr/bin/env bash
# Manages the SIP accounts of the terminals (installed as sht-sip).
#
#   sudo sht-sip add terminal1      new account, prints its password once
#   sudo sht-sip reset terminal1    new password for an existing account
#   sudo sht-sip remove terminal1
#   sudo sht-sip list               accounts and whether a device is registered
#
# The passwords are stored only in /etc/asterisk/pjsip_terminals.conf
# (root:asterisk, 0640).

set -euo pipefail

FILE="${SHT_SIP_FILE:-/etc/asterisk/pjsip_terminals.conf}"

if [[ $EUID -ne 0 ]]; then
    echo "Please run with sudo." >&2
    exit 1
fi

usage() {
    sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'
    exit 1
}

valid_name() {
    [[ "$1" =~ ^[a-z][a-z0-9]{0,31}$ ]] || {
        echo "Name must be lower case letters and digits, starting with a letter." >&2
        exit 1
    }
}

exists() { grep -q "^\[$1\](terminal)$" "$FILE"; }

remove_block() {
    # Deletes the three sections of one account (endpoint, auth, aor).
    local tmp
    tmp="$(mktemp)"
    awk -v n="$1" '
        /^\[/ { skip = ($0 ~ "^\\[" n "\\]\\(terminal") }
        !skip' "$FILE" > "$tmp"
    install -o root -g asterisk -m 0640 "$tmp" "$FILE"
    rm -f "$tmp"
}

add_block() {
    local name="$1" password
    password="$(openssl rand -base64 24 | tr -d '/+=' | cut -c1-24)"
    cat >> "$FILE" <<CONF

[$name](terminal)
auth = $name
aors = $name

[$name](terminal-auth)
username = $name
password = $password

[$name](terminal-aor)
CONF
    echo "Account: $name"
    echo "Password: $password"
    echo "(shown only now; enter it in the terminal or softphone)"
}

reload() { sudo -u asterisk asterisk -rx "module reload res_pjsip.so" >/dev/null; }

case "${1:-}" in
    add)
        valid_name "${2:-}"
        exists "$2" && { echo "$2 already exists (use reset)." >&2; exit 1; }
        add_block "$2"
        reload
        ;;
    reset)
        valid_name "${2:-}"
        exists "$2" || { echo "$2 does not exist." >&2; exit 1; }
        remove_block "$2"
        add_block "$2"
        reload
        ;;
    remove)
        valid_name "${2:-}"
        exists "$2" || { echo "$2 does not exist." >&2; exit 1; }
        remove_block "$2"
        reload
        echo "Removed $2."
        ;;
    list)
        sudo -u asterisk asterisk -rx "pjsip show endpoints" | grep -E "Endpoint:|Contact:" || true
        ;;
    *)
        usage
        ;;
esac
