# pi_server: central server on the Raspberry Pi

Runs on a Raspberry Pi 400 with Raspberry Pi OS Lite (64-bit).

| Service   | Purpose                                      | Status      |
|-----------|----------------------------------------------|-------------|
| Mosquitto | MQTT broker between terminals and Pi         | running     |
| SQLite    | central employee and card database           | running     |
| Python    | answers the terminals' RFID requests (`sht-rfid`) | running |
| Asterisk  | SIP telephony between the terminals          | planned     |

## Network

Pi and terminals are on the school WLAN `HTL-WLAN-IoT` (WPA2-Personal).
Measurement laptop to Pi on the IoT WLAN, 2026-12-04, early morning:

| Measurement                 | Result                |
|-----------------------------|-----------------------|
| TCP laptop to Pi            | 64 Mbit/s             |
| TCP Pi to laptop            | 62 Mbit/s             |
| UDP 200 kbit/s, 30 s        | jitter 0.8 ms, 0 % loss |
| Ping (avg/max)              | 9 ms / 28 ms          |

The devices can reach each other (no client isolation). A G.711 call needs
about 87 kbit/s per direction. Still open: a measurement during lessons and
approval by the school IT.

## Installation

Clone the repository on the Pi and run the install script:

```bash
git clone https://github.com/TheGplex/smart-home-terminal.git
cd smart-home-terminal
sudo pi_server/deploy/install.sh
```

The script sets up:

| What                        | Where                                      |
|-----------------------------|--------------------------------------------|
| System user without login   | `sht`                                      |
| Python environment          | `/opt/sht/venv`                            |
| Configuration               | `/etc/sht/rfid_service.toml`               |
| Secrets (0640, root:sht)    | `/etc/sht/pepper`, `/etc/sht/mqtt_password`|
| Database                    | `/var/lib/sht/rfid.db`                     |
| Broker configuration        | `/etc/mosquitto/conf.d/sht.conf`, `/etc/mosquitto/acl` |
| Private CA (root only)      | `/etc/sht/tls/ca.key`, `/etc/sht/tls/ca.crt` |
| Broker TLS certificate      | `/etc/mosquitto/certs/server.crt`, `server.key` |
| Service                     | `sht-rfid.service`                         |
| Admin command               | `/usr/local/bin/sht-admin`                 |

It can be run again after every `git pull`. Pepper, MQTT password,
configuration and database are never overwritten.

**The pepper (`/etc/sht/pepper`) must never be lost or changed.**
Without it no enrolled card matches anymore. The same applies to the CA
(`/etc/sht/tls/ca.key` and `ca.crt`): without it all terminals have to be
reflashed. Both belong in the backup, but never in the repository.

### TLS

| Port | Who               | Encryption                          |
|------|-------------------|-------------------------------------|
| 8883 | terminals on WLAN | TLS, certificate from the private CA |
| 1883 | `localhost` only  | none, for the RFID service and tests |

Create the CA certificate for the terminals as a header and fetch it on the
laptop with `scp` (details in the `NFC_DB` README):

```bash
sudo pi_server/deploy/ca-header.sh > ~/mqtt_ca.h
```

The server certificate contains the host name, the `.local` name and the
Pi's IPv4 addresses. If the IP changes, reissue it (the CA stays, the
terminals do not need to be reflashed):

```bash
sudo pi_server/deploy/make-certs.sh --renew
sudo systemctl restart mosquitto
```

The service logs in as MQTT user `server` with a random password.
Terminals get their own users:

```bash
sudo mosquitto_passwd /etc/mosquitto/passwd terminal1
sudo systemctl restart mosquitto
sht-admin terminal add terminal1 "Entrance" --location "Room 214"
```

## Administration

```bash
sht-admin employee add Gabriel Bolena --role admin
sht-admin employee list
sht-admin enroll --employee 1 --terminal terminal1   # assign the next card there
sht-admin card list
sht-admin card block 3                                # block a lost card
sht-admin employee disable 2                          # disable an employee
sht-admin session list                                # who is logged in where
sht-admin session logout 2                            # log a person out (--all: everyone)
sht-admin log                                         # recent access attempts
```

Service and logs:

```bash
systemctl status sht-rfid
journalctl -u sht-rfid -f
```

## Testing without a terminal

`mosquitto_rr` sends a request and waits for the response, just like a
terminal, here over TLS:

```bash
sudo cp /etc/sht/tls/ca.crt /tmp/sht-ca.crt
mosquitto_rr -h localhost -p 8883 --cafile /tmp/sht-ca.crt -u terminal1 -P 'PASSWORD' \
  -t sht/terminal/terminal1/rfid/request -e sht/terminal/terminal1/rfid/response \
  -m '{"req":1,"uid":"04A1B2C3"}'
```

The protocol is described in [`docs/protocol.md`](docs/protocol.md).

## Development

```bash
cd pi_server
python3 -m venv .venv && . .venv/bin/activate
pip install -e ".[dev]"
pytest
```

## Security

- Passwords and the `passwd` file are **not** stored in the repository.
- Each terminal may only use its own topics (ACL).
- Card UIDs are hashed with HMAC-SHA256 and the pepper; no UID is ever stored
  in the database or the log.
- The service runs as its own user with systemd hardening and may only write
  to `/var/lib/sht`.
- Terminals talk to the broker over TLS only (port 8883). Plain text on 1883
  is reachable only locally on the Pi.
- The terminals check that the certificate was issued by the private CA for
  their `MQTT_HOST`. The CA key on the Pi is readable by root only.

## Telephony (Asterisk)

Debian 13 has no Asterisk package, so a script builds the current long-term
release (22.x) from the official source and installs the configuration from
`asterisk/`. The first run takes 30 to 60 minutes; later runs only update
the configuration.

```bash
sudo pi_server/deploy/install-asterisk.sh
```

Asterisk runs as its own user `asterisk` (`asterisk.service`). SIP uses UDP
port 5060, audio (RTP) the ports 10000–10200, only inside the school network.

Every terminal gets a SIP account with the same name as its MQTT user:

```bash
sudo sht-sip add terminal1     # prints the password once
sudo sht-sip list              # accounts and registered devices
sudo sht-sip reset terminal1   # new password
```

The passwords live only in `/etc/asterisk/pjsip_terminals.conf`.

| Number | Effect |
|---|---|
| `600` | echo test: you hear yourself |
| `terminal2` | calls the terminal with this name |

### Testing with Linphone

In Linphone: *Use a SIP account*, user name `terminal1`, the password from
`sht-sip`, domain = IP of the Pi, transport UDP. A second device (e.g. a phone
in the same WLAN) logs in as `terminal2`. Then call `600` (echo) or
`terminal2`.

Asterisk console: `sudo -u asterisk asterisk -r`, e.g. `pjsip show endpoints`.
