# Sourced by files.sh (step 20), after the window has closed: on a bus of its own that reads
# uqportal's D-Bus service file, "Show in folder" with no uqportal running starts one, which
# shows the file's folder with the file picked; a second `uqportal --daemon` leaves at once.
mkdir -p "$work/services"
sed "s|^Exec=/usr/bin/uqportal|Exec=$build/uqportal|" "$repo/data/io.github.asafelobotomy.uqportal.FileManager1.service" \
    > "$work/services/io.github.asafelobotomy.uqportal.FileManager1.service"
# Only the test's service folder: an installed Dolphin claims the same name.
cat > "$work/bus.conf" <<EOF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=/tmp</listen>
  <servicedir>$work/services</servicedir>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
EOF
dbus-daemon --config-file="$work/bus.conf" --nofork --print-address=9 9>"$work/bus.addr" >>"$out/files.log" 2>&1 &
busd=$!
trap 'kill $busd 2>/dev/null || true; rm -rf "$work"' EXIT
for _ in $(seq 25); do [ -s "$work/bus.addr" ] && break; sleep 0.2; done
outer_bus=$DBUS_SESSION_BUS_ADDRESS
DBUS_SESSION_BUS_ADDRESS=$(head -n1 "$work/bus.addr")
export DBUS_SESSION_BUS_ADDRESS
owner() { gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
    --method org.freedesktop.DBus.NameHasOwner "$1" 2>/dev/null; }
[ "$(owner org.freedesktop.FileManager1)" = "(false,)" ] || fail "something already owns FileManager1 on the test bus"
rm -f "$work/opened" "$work/viewed"
gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
    --method org.freedesktop.FileManager1.ShowItems "['file://$D/Reports/2025.txt']" '' >/dev/null \
    || fail "D-Bus didn't start uqportal for FileManager1.ShowItems"
window Reports
shot 58-started-by-dbus
"$build/uqportal" --daemon 2>>"$out/files.log" || fail "a second uqportal --daemon didn't leave quietly"
[ "$(xdotool search --name '^Reports' | wc -l)" = 1 ] || fail "a second window opened"
xdotool key Return
for _ in $(seq 25); do [ -f "$work/opened" ] || [ -f "$work/viewed" ] && break; sleep 0.2; done
case "$(cat "$work/opened" "$work/viewed" 2>/dev/null)" in *"$D/Reports/2025.txt") ;; *) fail "the started uqportal didn't pick 2025.txt" ;; esac
xdotool key ctrl+q
for _ in $(seq 25); do [ "$(owner org.freedesktop.FileManager1)" = "(false,)" ] && break; sleep 0.2; done
[ "$(owner org.freedesktop.FileManager1)" = "(false,)" ] || fail "the started uqportal didn't leave when its window closed"
kill $busd
DBUS_SESSION_BUS_ADDRESS=$outer_bus
echo "ok: with no uqportal running, Show in folder started one through D-Bus, which picked the file and left when closed"
