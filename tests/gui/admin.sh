#!/bin/sh
# Changes in an administrator's folder, end to end: a normal user, the real pkexec and polkitd,
# and a folder only root may change. A rig for a privileged container or a VM, not for CI: it
# needs root, adds a test user, and INSTALLS this build's uqportal, uqportal-admin and polkit
# action under /usr (pkexec only matches the action for the installed path). A polkit rule
# stands in for the password window: it says yes while /tmp/uqadmin-allow exists. Under Xvfb,
# with real keys (xdotool):
#   1. the folder says it is the administrator's; New folder there is made by root;
#   2. Rename and Paste go the same way;
#   3. Delete asks first (no trash), Enter cancels, the button deletes;
#   4. when polkit says no, nothing changes and the window says so.
#   sh tests/gui/admin.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: admin.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)
A=/srv/uqadmin

if [ -z "${ADM_INNER:-}" ]; then
    [ "$(id -u)" = 0 ] || { echo "admin.sh needs root" >&2; exit 2; }
    id uqtest >/dev/null 2>&1 || useradd -m uqtest
    install -Dm755 "$build/uqportal" /usr/bin/uqportal
    install -Dm755 "$build/uqportal-admin" /usr/lib/uqportal/uqportal-admin
    sed 's|@UQPORTAL_ADMIN_PATH@|/usr/lib/uqportal/uqportal-admin|' "$here/../../data/io.github.asafelobotomy.uqportal.admin.policy.in" \
        > /usr/share/polkit-1/actions/io.github.asafelobotomy.uqportal.admin.policy
    cat > /etc/polkit-1/rules.d/49-uqportal-test.rules <<'RULE'
polkit.addRule(function(action, subject) {
    if (action.id != "io.github.asafelobotomy.uqportal.admin" || subject.user != "uqtest")
        return polkit.Result.NOT_HANDLED;
    try { polkit.spawn(["/usr/bin/test", "-e", "/tmp/uqadmin-allow"]); } catch (e) { return polkit.Result.NO; }
    return polkit.Result.YES;
});
RULE
    rm -rf "$A" && mkdir -p "$A" && printf 'root wrote this\n' > "$A/hosts.conf" && chmod 755 "$A"
    rm -rf /home/uqtest/Documents && mkdir -p /home/uqtest/Documents && printf 'mine\n' > /home/uqtest/Documents/mine.txt
    chown -R uqtest:uqtest /home/uqtest/Documents
    chmod a+rx "$out" && chmod a+rwx "$out"
    mkdir -p /run/dbus
    pgrep -f 'dbus-daemon --system' >/dev/null || { rm -f /run/dbus/pid; dbus-daemon --system --fork; }
    /usr/lib/polkit-1/polkitd --no-debug >/tmp/polkitd.log 2>&1 &
    polkit=$!
    Xvfb :96 -noreset -ac -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb $polkit 2>/dev/null || true; rm -f /etc/polkit-1/rules.d/49-uqportal-test.rules /tmp/uqadmin-allow' EXIT
    sleep 1
    runuser -u uqtest -- env ADM_INNER=1 DISPLAY=:96 dbus-run-session -- sh "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME=/home/uqtest XDG_CONFIG_HOME="$work/config" XDG_STATE_HOME="$work/state"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/share" XDG_RUNTIME_DIR="$work/run" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
mkdir -p "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
: > /tmp/uqadmin-allow

fail() { echo "FAIL: $*" >&2; import -window root "$out/fail.png" 2>/dev/null || true; tail -n 20 "$out/admin.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
owner() { stat -c %U "$1" 2>/dev/null || true; }
# Waits until `test "$@"` holds.
until_() { for _ in $(seq 40); do test "$@" && return 0; sleep 0.2; done; return 1; }
address() {
    xdotool key ctrl+l ctrl+a
    xdotool type --delay 30 "$1"
    xdotool key Return
    sleep 1
}

/usr/bin/uqportal "$A" 2>"$out/admin.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work" 2>/dev/null || true' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^uqadmin' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no window"
xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 0.8

# 1. New folder, made by root after polkit's yes.
xdotool key ctrl+shift+n
sleep 0.5
xdotool type --delay 30 'made here'
xdotool key Return
until_ -d "$A/made here" || fail "New folder wasn't made in the administrator's folder"
[ "$(owner "$A/made here")" = root ] || fail "the new folder belongs to $(owner "$A/made here"), not root"
sleep 1
shot 70-admin-folder
echo "ok: New folder in an administrator's folder was made by root"

# 2. Rename (the new folder is picked), then a file of ours pasted in.
xdotool key F2
sleep 0.5
xdotool key ctrl+a
xdotool type --delay 30 'renamed'
xdotool key Return
until_ -d "$A/renamed" || fail "Rename didn't happen"
[ ! -e "$A/made here" ] || fail "Rename left the old name"
address "$HOME/Documents"
xdotool mousemove 600 300 click 1 key ctrl+a ctrl+c
address "$A"
xdotool mousemove 600 400 click 1 key ctrl+v
until_ -f "$A/mine.txt" || fail "Paste didn't copy the file in"
[ "$(owner "$A/mine.txt")" = root ] && [ -f "$HOME/Documents/mine.txt" ] || fail "the pasted copy isn't root's, or the original is gone"
echo "ok: Rename and Paste went through the administrator too"

# 3. Delete asks first; Enter cancels; the button deletes for good.
sleep 1
xdotool key ctrl+a Delete
sleep 0.6
shot 71-admin-delete
xdotool key Return
sleep 0.5
[ -f "$A/hosts.conf" ] || fail "Enter on the question deleted things"
xdotool key Delete
sleep 0.5
xdotool key Tab space
until_ ! -e "$A/hosts.conf" || fail "Delete didn't remove the files"
[ -z "$(ls -A "$A")" ] || fail "Delete left: $(ls -A "$A")"
echo "ok: Delete asked first, then deleted for good"

# 4. Polkit says no: nothing is made, and the window says why.
rm -f /tmp/uqadmin-allow
xdotool key ctrl+shift+n
sleep 0.5
xdotool type --delay 30 'never'
xdotool key Return
sleep 2.5
[ ! -e "$A/never" ] || fail "a folder was made without the administrator's yes"
shot 72-admin-refused
echo "ok: without the administrator's yes nothing changed"
echo "all administrator checks passed"
