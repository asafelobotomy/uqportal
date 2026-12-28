#!/bin/sh
# Drives in the side list against the real disk service (UDisks2), with loop devices standing in
# for a USB stick and an encrypted drive. Needs root in a privileged container (loop devices,
# device-mapper), so CI's unprivileged job doesn't run it:
#   docker run --privileged … sh tests/gui/drives.sh BUILD_DIR [OUT]
#   1. a drive that isn't mounted is listed; a click mounts it and opens it;
#   2. its eject button unmounts it;
#   3. an encrypted drive asks for its passphrase, a wrong one says so, the right one opens it;
#   4. ejecting that locks it again.
# 3 and 4 need the kernel's device-mapper (dm_crypt); without it they are skipped, and say so.
set -eu
build=$(cd "${1:?usage: drives.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)
fail() { echo "FAIL: $*" >&2; exit 1; }
[ "$(id -u)" = 0 ] || fail "run as root in a privileged container"

if [ -z "${DRIVES_INNER:-}" ]; then
    export DRIVES_INNER=1 DISPLAY=:96
    mkdir -p /run/dbus
    dbus-uuidgen --ensure
    pgrep -f 'dbus-daemon --system' >/dev/null || dbus-daemon --system --fork
    pgrep systemd-udevd >/dev/null || /usr/lib/systemd/systemd-udevd --daemon
    pkill udisksd 2>/dev/null || true
    Xvfb :96 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_STATE_HOME="$work/home/.local/state"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
mkdir -p "$HOME/Documents"

truncate -s 64M "$work/stick.img" "$work/vault.img"
mkfs.ext4 -q -L HOLIDAY "$work/stick.img"
stick=$(losetup --find --show "$work/stick.img")
vault=
crypt=
if printf 'open sesame' | cryptsetup luksFormat -q --pbkdf pbkdf2 --pbkdf-force-iterations 1000 "$work/vault.img" - 2>/dev/null; then
    vault=$(losetup --find --show "$work/vault.img")
    if printf 'open sesame' | cryptsetup open "$vault" uqvault - 2>/dev/null; then
        mkfs.ext4 -q -L Vault /dev/mapper/uqvault
        cryptsetup close uqvault
        crypt=1
    else
        losetup -d "$vault"
        vault=
    fi
fi
cleanup() {
    kill "${svc:-0}" 2>/dev/null || true
    umount /run/media/root/HOLIDAY /run/media/root/Vault 2>/dev/null || true
    for m in /dev/mapper/luks-*; do [ -e "$m" ] && cryptsetup close "$m" 2>/dev/null || true; done
    losetup -d "$stick" $vault 2>/dev/null || true
    pkill udisksd 2>/dev/null || true
    rm -rf "$work"
}
trap cleanup EXIT
udevadm trigger --subsystem-match=block
udevadm settle
/usr/lib/udisks2/udisksd >"$out/udisksd.log" 2>&1 &
sleep 3
udisksctl info -b "$stick" >/dev/null || fail "the disk service doesn't see $stick"

"$build/uqportal" service 2>"$out/drives-service.log" &
svc=$!
for _ in $(seq 50); do
    gdbus introspect --session --dest org.freedesktop.impl.portal.desktop.uq \
        --object-path /org/freedesktop/portal/desktop >/dev/null 2>&1 && break
    sleep 0.2
done
ay() { printf '<@ay [%s0]>' "$(printf '%s' "$1" | od -An -tu1 -v | tr -s ' \n' ',' | sed 's/^,//')"; }
gdbus call --session --timeout 120 --dest org.freedesktop.impl.portal.desktop.uq \
    --object-path /org/freedesktop/portal/desktop --method org.freedesktop.impl.portal.FileChooser.OpenFile \
    /org/freedesktop/portal/desktop/request/1_1/d1 org.mozilla.firefox '' 'Pick a file' \
    "{'current_folder': $(ay "$HOME/Documents")}" > "$work/out" &
for _ in $(seq 60); do
    id=$(xdotool search --name 'Pick a file' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "${id:-}" ] || fail "no dialog"
xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
sleep 1.5
eval "$(xdotool getwindowgeometry --shell "$id")"
import -window root "$out/20-drives.png"
# The side list: Home, Recent, Documents, then Drives: Computer (264) and below it the two
# loop drives by name ("64 MB encrypted drive", "HOLIDAY"). Rows are 36 px apart.
row() { xdotool mousemove $((X + 90)) $((Y + $1)) click 1; }
ejectAt() { xdotool mousemove $((X + 176)) $((Y + $1)) click 1; }
first=${DRIVES_FIRST_Y:-300}
[ -n "$crypt" ] || first=$((first - 36)) # no encrypted drive above HOLIDAY
row $((first + 36))
sleep 2.5
import -window root "$out/21-drive-mounted.png"
mountpoint -q /run/media/root/HOLIDAY || fail "a click didn't mount HOLIDAY: $(ls /run/media/root 2>&1)"
echo "ok: a click on a drive that wasn't mounted mounted and opened it"
ejectAt $((first + 36))
sleep 2.5
import -window root "$out/22-drive-ejected.png"
mountpoint -q /run/media/root/HOLIDAY && fail "eject left HOLIDAY mounted"
echo "ok: its eject button unmounted it"
if [ -z "$crypt" ]; then
    echo "skipped: the encrypted drive checks (this kernel has no device-mapper)"
    xdotool key Escape
    echo "all drive checks that could run passed"
    exit 0
fi
row "$first"
sleep 1
xdotool type --delay 40 'wrong words'
import -window root "$out/23-unlock.png"
xdotool key Return
sleep 3
import -window root "$out/24-wrong-passphrase.png"
[ -e /run/media/root/Vault ] && fail "a wrong passphrase opened the drive"
row "$first"
sleep 1
xdotool type --delay 40 'open sesame'
xdotool key Return
sleep 4
import -window root "$out/25-unlocked.png"
mountpoint -q /run/media/root/Vault || fail "the right passphrase didn't open Vault: $(tail -n 3 "$out/drives-service.log")"
echo "ok: the encrypted drive asked for its passphrase, refused a wrong one and opened with the right one"
# Unlocked, it is listed as "Vault", after HOLIDAY.
ejectAt $((first + 36))
sleep 3
import -window root "$out/26-locked-again.png"
mountpoint -q /run/media/root/Vault && fail "eject left Vault mounted"
ls /dev/mapper/luks-* >/dev/null 2>&1 && fail "eject left the encrypted drive unlocked"
echo "ok: ejecting it unmounted and locked it again"
xdotool key Escape
echo "all drive checks passed"
