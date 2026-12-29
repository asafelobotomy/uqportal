#!/bin/sh
# The file manager's drive menu against the real disk service (UDisks2), with a loop device for a
# USB stick. Needs root in a privileged container, like drives.sh, and the format tools
# (ntfsprogs, exfatprogs, dosfstools, e2fsprogs); not in CI:
#   docker run --privileged … sh tests/gui/drivetools.sh BUILD_DIR [OUT]
#   1. right-click a drive: its menu; Rename… gives it a new name;
#   2. Format… lists the kinds (exFAT first), and formats it as NTFS with a name;
#   3. Check and repair runs the NTFS check and says how it went.
# Mounting what was made needs the kernel's own driver for it; where this kernel has none (a
# cloud box without ntfs3/ntfs), ntfs-3g opens NTFS, or the check says it can't.
set -eu
build=$(cd "${1:?usage: drivetools.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)
fail() { echo "FAIL: $*" >&2; import -window root "$out/fail.png" 2>/dev/null || true; tail -n 20 "$out/drivetools.log" >&2 || true; exit 1; }
[ "$(id -u)" = 0 ] || fail "run as root in a privileged container"

if [ -z "${DRIVES_INNER:-}" ]; then
    export DRIVES_INNER=1 DISPLAY=:96
    mkdir -p /run/dbus
    rm -f /run/dbus/pid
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
mkdir -p "$HOME/Documents" "$XDG_DATA_HOME"

truncate -s 96M "$work/stick.img"
mkfs.ext4 -q -L HOLIDAY "$work/stick.img"
stick=$(losetup --find --show "$work/stick.img")
cleanup() {
    kill "${app:-0}" 2>/dev/null || true
    for m in /run/media/root/*; do umount "$m" 2>/dev/null || true; done
    losetup -d "$stick" 2>/dev/null || true
    pkill udisksd 2>/dev/null || true
    rm -rf "$work"
}
trap cleanup EXIT
udevadm trigger --subsystem-match=block
udevadm settle
/usr/lib/udisks2/udisksd >"$out/udisksd.log" 2>&1 &
sleep 3
udisksctl info -b "$stick" >/dev/null || fail "the disk service doesn't see $stick"
label() { blkid -s LABEL -o value "$stick" 2>/dev/null || true; }
kind() { blkid -s TYPE -o value "$stick" 2>/dev/null || true; }

"$build/uqportal" "$HOME/Documents" 2>"$out/drivetools.log" &
app=$!
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Documents' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
sleep 1.5
eval "$(xdotool getwindowgeometry --shell "$id")"
# The side list: Home, Recent, Documents, Trash, then Drives: Computer and the stick below it.
y=${DRIVE_Y:-290}
menuOn() { xdotool mousemove $((X + 90)) $((Y + y)) click 3; sleep 0.8; }
# The menu opens at the pointer: Open, Rename…, Check and repair, Format…, Eject/Unmount.
item() { xdotool mousemove $((X + 160)) $((Y + y + $1)) click 1; sleep 0.8; }
RENAME=75 CHECK=107 FORMAT=139

menuOn
import -window root "$out/31-drive-menu.png"
item $RENAME
xdotool key ctrl+a
xdotool type --delay 30 'TRIPS'
import -window root "$out/32-rename.png"
xdotool key Return
for _ in $(seq 40); do [ "$(label)" = TRIPS ] && break; sleep 0.25; done
[ "$(label)" = TRIPS ] || fail "Rename didn't rename the drive (label “$(label)”)"
echo "ok: Rename… renamed the drive"
sleep 1.5
menuOn
item $FORMAT
import -window root "$out/33-format-dialog.png"
# The kinds: exFAT (picked), NTFS, FAT32, ext4, Btrfs, then the name and the buttons.
click() { xdotool mousemove $((X + $1)) $((Y + $2)) click 1; sleep 0.5; }
click 560 260
xdotool mousemove $((X + 560)) $((Y + 516)) click --repeat 3 1
xdotool type --delay 30 'WINDATA'
import -window root "$out/34-format-ntfs.png"
click 709 567
for _ in $(seq 80); do [ "$(kind)" = ntfs ] && break; sleep 0.25; done
[ "$(kind)" = ntfs ] && [ "$(label)" = WINDATA ] || fail "Format didn't make an NTFS drive called WINDATA ($(kind), “$(label)”)"
echo "ok: Format… made an NTFS drive called WINDATA"
sleep 3
import -window root "$out/35-formatted.png"
if mountpoint -q /run/media/root/WINDATA; then
    echo "ok: the new drive was opened ($(findmnt -no FSTYPE /run/media/root/WINDATA))"
else
    echo "note: this kernel can't open NTFS, so the new drive stayed closed"
fi
menuOn
import -window root "$out/36-ntfs-menu.png"
item $CHECK
# It is closed for the check and opened again after; the note shows for a few seconds.
for _ in $(seq 40); do mountpoint -q /run/media/root/WINDATA || break; sleep 0.1; done
for _ in $(seq 120); do mountpoint -q /run/media/root/WINDATA && break; sleep 0.1; done
sleep 0.6
import -window root "$out/37-checked.png"

echo "all drive menu checks passed"
