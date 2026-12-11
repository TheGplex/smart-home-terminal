#!/usr/bin/env bash
# Builds Asterisk from the official source and installs the configuration.
# Run from the repository:  sudo pi_server/deploy/install-asterisk.sh
#
# Debian 13 (trixie) has no Asterisk package, so it is compiled here.
# The first run takes 30 to 60 minutes on a Pi 400. Later runs only update
# the configuration, unless ASTERISK_VERSION changes.
# SIP passwords (pjsip_terminals.conf) are never overwritten.

set -euo pipefail

ASTERISK_VERSION="22.12.0"   # long-term support release
URL="https://downloads.asterisk.org/pub/telephony/asterisk"
SRC=/usr/local/src

if [[ $EUID -ne 0 ]]; then
    echo "Please run with sudo." >&2
    exit 1
fi

DEPLOY="$(cd "$(dirname "$0")" && pwd)"
CONF="$(dirname "$DEPLOY")/asterisk"

step() { echo -e "\n==> $*"; }
# set -e stops silently; name the failing command instead.
trap 'echo "FAILED in line $LINENO: $BASH_COMMAND" >&2' ERR

installed_version() {
    /usr/sbin/asterisk -V 2>/dev/null | awk '{print $2}' || true
}

if [[ "$(installed_version)" != "$ASTERISK_VERSION" ]]; then
    step "Build packages"
    apt-get install -y -q build-essential pkg-config wget bzip2 patch \
        libedit-dev libjansson-dev libxml2-dev uuid-dev libsqlite3-dev \
        libssl-dev libsrtp2-dev libcurl4-openssl-dev libncurses-dev >/dev/null

    step "Download Asterisk $ASTERISK_VERSION"
    install -d -m 0755 "$SRC"
    cd "$SRC"
    TARBALL="asterisk-$ASTERISK_VERSION.tar.gz"
    SUMS="asterisk-$ASTERISK_VERSION.sha256"   # checksum file has no .tar.gz
    wget -nv -N "$URL/$TARBALL" "$URL/$SUMS"
    # Line for the tarball; if the file has only a bare hash, take that.
    expected="$(awk -v f="$TARBALL" 'index($0, f) {print $1; exit}' "$SUMS")"
    [[ -n "$expected" ]] || expected="$(awk 'NF {print $1; exit}' "$SUMS")"
    actual="$(sha256sum "$TARBALL" | awk '{print $1}')"
    if [[ -z "$expected" || "$expected" != "$actual" ]]; then
        echo "Checksum mismatch for $TARBALL, aborting." >&2
        exit 1
    fi
    echo "Checksum ok."
    rm -rf "asterisk-$ASTERISK_VERSION"
    tar xzf "$TARBALL"
    cd "asterisk-$ASTERISK_VERSION"

    step "Build (takes a while)"
    ./configure --prefix=/usr --sysconfdir=/etc --localstatedir=/var \
        --libdir=/usr/lib --with-pjproject-bundled >/dev/null
    make menuselect.makeopts >/dev/null
    make -j"$(nproc)" >/dev/null
    make install >/dev/null
    echo "Installed: $(/usr/sbin/asterisk -V)"
else
    step "Asterisk $ASTERISK_VERSION already installed"
fi

step "System user asterisk"
if ! id asterisk >/dev/null 2>&1; then
    useradd --system --home-dir /var/lib/asterisk --shell /usr/sbin/nologin asterisk
fi
for d in /var/lib/asterisk /var/spool/asterisk /var/log/asterisk; do
    install -d -o asterisk -g asterisk -m 0750 "$d"
done
chown -R asterisk:asterisk /var/lib/asterisk /var/spool/asterisk /var/log/asterisk

step "Configuration /etc/asterisk"
install -d -o root -g asterisk -m 0750 /etc/asterisk
for f in asterisk.conf modules.conf logger.conf rtp.conf pjsip.conf extensions.conf; do
    install -o root -g asterisk -m 0640 "$CONF/$f" "/etc/asterisk/$f"
done
if [[ ! -f /etc/asterisk/pjsip_terminals.conf ]]; then
    install -o root -g asterisk -m 0640 /dev/null /etc/asterisk/pjsip_terminals.conf
fi
install -m 0755 "$DEPLOY/sip-terminal.sh" /usr/local/bin/sht-sip

step "Service asterisk"
install -m 0644 "$DEPLOY/asterisk.service" /etc/systemd/system/asterisk.service
systemctl daemon-reload
systemctl enable asterisk >/dev/null 2>&1
systemctl restart asterisk
sleep 3
systemctl is-active --quiet asterisk && echo "asterisk is running."

echo -e "\nDone. Create SIP accounts with: sudo sht-sip add terminal1"
echo "Console: sudo -u asterisk asterisk -r"
