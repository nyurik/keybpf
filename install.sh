#!/bin/sh
# Install keybpf from this directory, or remove it: sudo ./install.sh [uninstall]
set -eu
cd "$(dirname "$0")"
bpf=0010-Logitech__ERGO-K860

if [ "${1:-}" = uninstall ]; then
    rm -f /usr/local/bin/keybpf /etc/udev/rules.d/70-keybpf.rules
    rm -f "/etc/udev-hid-bpf/$bpf.bpf.o" "/etc/udev/rules.d/99-hid-bpf-$bpf.rules"
else
    command -v udev-hid-bpf > /dev/null || { echo 'Install udev-hid-bpf first' >&2; exit 1; }
    install -m 755 keybpf /usr/local/bin/
    install -m 644 70-keybpf.rules /etc/udev/rules.d/
    udev-hid-bpf install --force "$bpf.bpf.o" > /dev/null
fi
udevadm control --reload
echo 'Done. Switch the keyboard off and on to apply.'
