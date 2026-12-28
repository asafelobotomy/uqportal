#!/bin/sh
# Reaching other places with real keys and a real pointer (stand-ins for Tailscale, bindaru
# and the apps):
#   1. Network in the side list shows the folders connected before; Delete forgets one;
#   2. Send to in a file's menu lists the devices on Tailscale, and a click sends the file;
#   3. Open with › Other app… lists every app; typing finds one and Enter opens the file in it;
#   4. Find an app… there asks bindaru for apps for that kind of file.
# Screenshots go to OUT (default shots/).
#   sh tests/gui/reaching.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: reaching.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${REACH_INNER:-}" ]; then
    export REACH_INNER=1 DISPLAY=:87
    Xvfb :87 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${REACH_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
W="$HOME/Work"
state="$XDG_STATE_HOME/uqportal"
mkdir -p "$W" "$state" "$XDG_DATA_HOME/applications" "$work/bin"
printf 'notes\n' > "$W/notes.txt"
printf 'smb://nas/photos\nsftp://me@web/srv/www\n' > "$state/servers"
# Tailscale: two devices; `file cp` writes down what it was given.
cat > "$work/bin/tailscale" <<TS
#!/bin/sh
if [ "\$1" = status ]; then
    echo '{"BackendState":"Running","Self":{"UserID":1},"Peer":{"a":{"HostName":"desk","DNSName":"desk.t.ts.net.","OS":"linux","UserID":1,"Online":true,"TailscaleIPs":["100.64.0.6"]},"b":{"HostName":"Pixel","DNSName":"pixel-9.t.ts.net.","OS":"android","UserID":1,"Online":true,"TailscaleIPs":["100.64.0.7"]}}}'
    exit 0
fi
printf '%s\n' "\$@" > "$work/sent"
TS
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/asked"\n' "$work" > "$work/bin/bindaru-gui"
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/opened"\n' "$work" > "$work/bin/zeta"
chmod +x "$work/bin/"*
export UQPORTAL_TAILSCALE="$work/bin/tailscale" UQPORTAL_BINDARU="$work/bin/bindaru-gui"
for a in Alpha Beta; do printf '[Desktop Entry]\nType=Application\nName=%s\nComment=An app\nExec=true %%f\n' "$a" > "$XDG_DATA_HOME/applications/$a.desktop"; done
printf '[Desktop Entry]\nType=Application\nName=Zeta Viewer\nComment=Looks at files\nExec=%s/bin/zeta %%f\n' "$work" > "$XDG_DATA_HOME/applications/zeta.desktop"

fail() { echo "FAIL: $*" >&2; import -window root "$out/reaching-fail.png" 2>/dev/null || true; tail -n 20 "$out/reaching.log" >&2 || true; exit 1; }
shot() { xdotool mousemove 1250 780; sleep 0.5; import -window root "$out/$1.png"; }
until_true() {
    for _ in $(seq 50); do if "$@" 2>/dev/null; then return 0; fi; sleep 0.2; done
    return 1
}
key() { xdotool key --window "$id" "$@"; sleep 0.4; }
# The file's menu, opened by the Menu key at the pointer on the only row and moved up to fit.
file_menu() { xdotool mousemove 520 117 click 1; sleep 0.4; key Menu; sleep 0.8; }

"$build/uqportal" "$W" 2>"$out/reaching.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Work' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1180 690
sleep 1.5

# 1. Network: the two remembered folders are listed; Tab goes from the address to the first,
#    Delete forgets it.
xdotool mousemove 100 "${REACH_NET_Y:-211}" click 1
sleep 1; shot reaching-network
xdotool key Tab
sleep 0.3
xdotool key Delete
until_true sh -c '! grep -q nas "$0"' "$state/servers" || fail "Delete didn't forget the first folder: $(cat "$state/servers")"
grep -q "sftp://me@web/srv/www" "$state/servers" || fail "forgetting one lost the other: $(cat "$state/servers")"
xdotool key Escape
sleep 0.5
echo "ok: 1 Network lists the folders connected before, and forgets one"

# 2. Send to: Email…, then the devices by name: desk, pixel-9.
file_menu
xdotool mousemove 580 "${REACH_SEND_Y:-233}" click 1
sleep 1; shot reaching-send-to
xdotool mousemove "${REACH_SUB_X:-900}" $(( ${REACH_SEND_Y:-233} + 32 )) click 1
until_true test -s "$work/sent" || fail "a click on a device sent nothing"
[ "$(tr '\n' ' ' < "$work/sent")" = "file cp -- $W/notes.txt 100.64.0.6: " ] || fail "tailscale was given: $(tr '\n' ' ' < "$work/sent")"
sleep 1; shot reaching-sent
echo "ok: 2 Send to sends a file to a device on Tailscale"

# 3. Open with has only "Other app…" here (no app is set for text).
file_menu
xdotool mousemove 580 "${REACH_WITH_Y:-169}" click 1
sleep 0.8
xdotool mousemove "${REACH_SUB_X:-900}" "${REACH_WITH_Y:-169}" click 1
sleep 1; shot reaching-other-app
xdotool type --delay 40 'zet'
sleep 0.5
xdotool key Return
until_true test -s "$work/opened" || fail "Enter didn't open the file in the app found"
[ "$(cat "$work/opened")" = "$W/notes.txt" ] || fail "the app was given: $(cat "$work/opened")"
echo "ok: 3 Other app opens the file in any installed app"

# 4. The same window's "Find an app…" button (bottom left).
file_menu
xdotool mousemove 580 "${REACH_WITH_Y:-169}" click 1
sleep 0.8
xdotool mousemove "${REACH_SUB_X:-900}" "${REACH_WITH_Y:-169}" click 1
sleep 1
xdotool mousemove "${REACH_FIND_X:-432}" "${REACH_FIND_Y:-581}" click 1
until_true test -s "$work/asked" || fail "Find an app didn't start bindaru"
[ "$(tr '\n' ' ' < "$work/asked")" = "--search txt " ] || fail "bindaru was asked: $(tr '\n' ' ' < "$work/asked")"
echo "ok: 4 Find an app asks bindaru"
echo "PASS: reaching"
