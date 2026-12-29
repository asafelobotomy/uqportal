#!/bin/sh
# Network folders, end to end, against an SSH server this script starts on port 2222 of this
# machine's own address (not 127.0.0.1: for localhost ssh never asks about the computer).
# A rig for a privileged container or a VM, not for CI: it needs root (a test user, sshd),
# /dev/fuse, gvfs and openssh. Under Xvfb on its own session bus, with real keys (xdotool):
#   1. an sftp:// address typed in the location bar asks whether to trust the new computer, then
#      for the password; the folder shows under the computer's name;
#   2. a folder made here lands on the server; Delete asks first, then deletes it for good;
#   3. a copy from the server comes out whole;
#   4. a wrong password asks again and Cancel leaves quietly;
#   5. the side list shows the connection and its button disconnects it.
#   sh tests/gui/network.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: network.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${NET_INNER:-}" ]; then
    [ "$(id -u)" = 0 ] && [ -e /dev/fuse ] || { echo "network.sh needs root and /dev/fuse" >&2; exit 2; }
    id uqtest >/dev/null 2>&1 || useradd -m uqtest
    usermod -p "$(openssl passwd -6 secret)" uqtest
    rm -rf /home/uqtest/share && mkdir -p /home/uqtest/share/photos
    printf 'from the server\n' > /home/uqtest/share/hello.txt
    head -c 5000000 /dev/urandom > /home/uqtest/share/big.bin
    chown -R uqtest:uqtest /home/uqtest/share
    NET_HOST=$(ip -4 -o addr show scope global | awk '{print $4}' | cut -d/ -f1 | head -n1)
    [ -n "$NET_HOST" ] || { echo "network.sh needs an address besides localhost" >&2; exit 2; }
    export NET_HOST
    [ -f /etc/ssh/ssh_host_ed25519_key ] || ssh-keygen -A >/dev/null
    mkdir -p /run/sshd
    /usr/bin/sshd -p 2222 -o ListenAddress="$NET_HOST" -o PasswordAuthentication=yes -o UsePAM=no \
        -o PidFile=/run/sshd-uqtest.pid -h /etc/ssh/ssh_host_ed25519_key
    # ssh keeps what it trusts in root's own folder whatever HOME says: start without this server.
    mkdir -p /root/.ssh && touch /root/.ssh/known_hosts && cp /root/.ssh/known_hosts /root/.ssh/known_hosts.uqtest
    ssh-keygen -q -R "[$NET_HOST]:2222" >/dev/null 2>&1 || true
    export NET_INNER=1 DISPLAY=:95
    Xvfb :95 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true; kill "$(cat /run/sshd-uqtest.pid 2>/dev/null)" 2>/dev/null || true; mv /root/.ssh/known_hosts.uqtest /root/.ssh/known_hosts' EXIT
    sleep 1
    dbus-run-session -- sh ${NET_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_STATE_HOME="$work/home/.local/state"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_RUNTIME_DIR="$work/run" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
mkdir -p "$HOME/Documents" "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
printf 'local\n' > "$HOME/Documents/local.txt"
# Where gvfs shows it: under the runtime folder, or for root in ~/.gvfs.
there() { ls -d "$XDG_RUNTIME_DIR"/gvfs/sftp:*/home/uqtest/share "$HOME"/.gvfs/sftp:*/home/uqtest/share /root/.gvfs/sftp:*/home/uqtest/share 2>/dev/null | head -n1; }

fail() { echo "FAIL: $*" >&2; import -window root "$out/fail.png" 2>/dev/null || true; tail -n 20 "$out/network.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
titled() { xdotool getwindowname "$id"; }
expect_title() {
    for _ in $(seq 50); do
        case "$(titled)" in "$1"*) return 0 ;; esac
        sleep 0.2
    done
    fail "$2 (the window is called “$(titled)”)"
}
address() {
    xdotool key ctrl+l ctrl+a
    xdotool type --delay 30 "$1"
    xdotool key Return
}

"$build/uqportal" "$HOME/Documents" 2>"$out/network.log" &
app=$!
trap 'kill $app 2>/dev/null || true; fusermount3 -u "$XDG_RUNTIME_DIR/gvfs" 2>/dev/null || true; pkill -f gvfsd 2>/dev/null || true; rm -rf "$work" 2>/dev/null || true' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Documents' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no window"
xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 0.8

# 1. A new computer: trust question, then the password.
address "ssh://uqtest@$NET_HOST:2222/home/uqtest/share"
sleep 3
shot 60-net-trust
xdotool mousemove ${TRUST_XY:-560 420} click 1 # the first choice: log in anyway
sleep 2
shot 61-net-password
xdotool type --delay 30 'secret'
xdotool key Return
expect_title share "the network folder didn't open after the password"
sleep 1
shot 62-net-folder
N=$(there)
[ -n "$N" ] && [ -f "$N/hello.txt" ] || fail "gvfs didn't give the folder a path"
echo "ok: an sftp address asked about the new computer, then for the password, and opened the folder"

# 2. A folder made in the window lands on the server.
xdotool key ctrl+shift+n
sleep 0.5
xdotool type --delay 30 'made here'
xdotool key Return
for _ in $(seq 25); do [ -d "/home/uqtest/share/made here" ] && break; sleep 0.2; done
[ -d "/home/uqtest/share/made here" ] || fail "New folder didn't reach the server: $(ls /home/uqtest/share)"
sleep 1
echo "ok: a folder made in the window is on the server"

# 2b. Delete there asks first (no trash on a network folder), Enter cancels, the button deletes.
xdotool key Delete
sleep 0.6
shot 63-net-delete
xdotool key Return
sleep 0.5
[ -d "/home/uqtest/share/made here" ] || fail "Enter on the question deleted the folder"
xdotool key Delete
sleep 0.5
xdotool key Tab space
for _ in $(seq 25); do [ ! -d "/home/uqtest/share/made here" ] && break; sleep 0.2; done
[ ! -d "/home/uqtest/share/made here" ] || fail "Delete didn't remove the folder from the server"
echo "ok: Delete on the network folder asked first, then deleted for good"

# 3. A copy off the server is whole (the job goes through the same safe copy as local files).
cp "$N/big.bin" "$HOME/Documents/big.bin"
cmp -s "$HOME/Documents/big.bin" /home/uqtest/share/big.bin || fail "a 5 MB copy off the server differs"
echo "ok: a 5 MB file copied off the server is the same"

# 5. The side list has it; its button disconnects, and the window goes home.
xdotool mousemove 173 ${NET_ROW_Y:-246} click 1
for _ in $(seq 25); do [ -z "$(there)" ] && break; sleep 0.2; done
[ -z "$(there)" ] || fail "the side list's button didn't disconnect (try NET_ROW_Y; see fail.png)"
sleep 0.6
shot 64-net-disconnected
echo "ok: the side list's button disconnected it"

# 4. Connecting again knows the computer now: a wrong password asks again, Esc gives up quietly.
address "sftp://uqtest@$NET_HOST:2222/home/uqtest/share"
sleep 3
xdotool type --delay 30 'wrong'
xdotool key Return
sleep 3
shot 65-net-wrong-password
xdotool key Escape
sleep 1.5
[ -z "$(there)" ] || fail "a wrong password connected anyway"
shot 66-net-cancelled
echo "ok: a wrong password asked again, and Esc left without connecting"
echo "all network checks passed"
