#!/bin/sh
# A disc image opened as a drive, against the real disk service (UDisks2). Needs root in a
# privileged container (loop devices), so CI's unprivileged job doesn't run it:
#   docker run --privileged … sh tests/gui/images.sh BUILD_DIR [OUT]
#   1. "Open as a drive" in a disc image's menu mounts it read-only and shows what it holds;
#   2. it is in the side list, and its eject button takes it away again, loop device and all.
set -eu
build=$(cd "${1:?usage: images.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)
fail() { echo "FAIL: $*" >&2; import -window root "$out/images-fail.png" 2>/dev/null || true; tail -n 12 "$out/images.log" >&2 || true; exit 1; }
[ "$(id -u)" = 0 ] || fail "run as root in a privileged container"

if [ -z "${IMAGES_INNER:-}" ]; then
    export IMAGES_INNER=1 DISPLAY=:88
    mkdir -p /run/dbus
    dbus-uuidgen --ensure
    pgrep -f 'dbus-daemon --system' >/dev/null || dbus-daemon --system --fork
    pgrep systemd-udevd >/dev/null || /usr/lib/systemd/systemd-udevd --daemon
    pkill udisksd 2>/dev/null || true
    Xvfb :88 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_STATE_HOME="$work/home/.local/state"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config"
export XDG_DATA_HOME="$work/home/.local/share" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
W="$HOME/Work"
mkdir -p "$W" "$work/disc" "$XDG_DATA_HOME"
printf 'on the disc\n' > "$work/disc/readme.txt"
# ext4 inside, as a card or stick image has: not every kernel here can read a CD's iso9660.
truncate -s 16M "$W/holiday.img"
mkfs.ext4 -q -L HOLIDAY -d "$work/disc" "$W/holiday.img"
before=$(losetup -a | wc -l)
cleanup() {
    kill "${app:-0}" 2>/dev/null || true
    umount /run/media/root/HOLIDAY 2>/dev/null || true
    pkill udisksd 2>/dev/null || true
    rm -rf "$work"
}
trap cleanup EXIT
/usr/lib/udisks2/udisksd >"$out/udisksd.log" 2>&1 &
sleep 3

until_true() {
    for _ in $(seq 60); do if "$@" 2>/dev/null; then return 0; fi; sleep 0.25; done
    return 1
}
"$build/uqportal" "$W" 2>"$out/images.log" &
app=$!
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Work' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1180 690
sleep 1.5

# 1. The only row is holiday.img; the Menu key opens its menu at the pointer, moved up to fit:
#    Open, Open with, Open as a drive.
xdotool mousemove 520 117 click 1
sleep 0.4
xdotool key --window "$id" Menu
sleep 0.8; import -window root "$out/images-menu.png"
xdotool mousemove 580 "${IMAGES_OPEN_Y:-164}" click 1
until_true test -f /run/media/root/HOLIDAY/readme.txt || fail "Open as a drive didn't mount the image: $(ls /run/media/root 2>&1)"
until_true sh -c 'xdotool getwindowname '"$id"' | grep -q "^HOLIDAY"' || fail "the window didn't go to the drive (title: $(xdotool getwindowname "$id"))"
grep -q ' /run/media/root/HOLIDAY .* ro[, ]' /proc/self/mountinfo || fail "the image isn't mounted read-only"
sleep 0.8; xdotool mousemove 1250 780; import -window root "$out/images-open.png"
echo "ok: 1 a disc image opens as a read-only drive"

# 2. Its row in the side list (the last one, below Computer) has the eject button.
xdotool mousemove 176 "${IMAGES_EJECT_Y:-495}" click 1
until_true sh -c '! mountpoint -q /run/media/root/HOLIDAY' || fail "eject left the image mounted"
until_true sh -c '[ "$(losetup -a | wc -l)" -le '"$before"' ]' || fail "eject left its loop device behind: $(losetup -a)"
[ -f "$W/holiday.img" ] || fail "the image file is gone"
sleep 0.8; import -window root "$out/images-ejected.png"
echo "ok: 2 eject takes the drive away again"
echo "PASS: images"
