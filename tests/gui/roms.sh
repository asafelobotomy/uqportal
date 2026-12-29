#!/bin/sh
# Games in the file manager: a cartridge shows as its drawing, and gets the cover on its sticker as
# soon as a picture of its name lands beside it, without a reload. Screenshots go to OUT.
#   sh tests/gui/roms.sh BUILD_DIR [OUT]
# UQ_MIME=<uq checkout>/packaging/mime uses uQ's own file types and drawings; without it a plain
# stand-in is drawn here.
set -eu
build=$(cd "${1:?usage: roms.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${ROMS_INNER:-}" ]; then
    export ROMS_INNER=1 DISPLAY=:94
    Xvfb :94 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
icons="$XDG_DATA_HOME/icons/hicolor/scalable/mimetypes"
mkdir -p "$XDG_CONFIG_HOME/uqportal" "$icons" "$XDG_DATA_HOME/mime/packages"
if [ -n "${UQ_MIME:-}" ]; then
    cp "$UQ_MIME"/icons/*.svg "$icons/"
    cp "$UQ_MIME/uq-roms.xml" "$XDG_DATA_HOME/mime/packages/"
    update-mime-database "$XDG_DATA_HOME/mime"
else
    cat > "$icons/uq-rom-snes.svg" <<'S'
<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64"><g><rect x="4" y="10" width="56" height="44" fill="#a9abb0"/></g><g id="art" fill="#6d5aa8"><rect x="15" y="14" width="34" height="28"/></g></svg>
S
fi
G="$HOME/SNES" # the folder says what the .zip files are
mkdir -p "$G"
printf x > "$G/Lantern Road (USA).zip"
printf x > "$G/Tidepool.zip"

fail() { echo "FAIL: $*" >&2; import -window root "$out/roms-fail.png" 2>/dev/null || true; tail -n 20 "$out/roms.log" >&2 || true; exit 1; }
# How many pixels on screen are the cover's own magenta.
cover() { import -window root miff:- | magick - -alpha off -format '%[fx:int(w*h*mean+0.5)]' -fill black +opaque '#ff00aa' -fill white -opaque '#ff00aa' -colorspace gray info:; }

"$build/uqportal" "$G" 2>"$out/roms.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^SNES' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 1.2
import -window root "$out/roms-00-plain.png"
[ "$(cover)" = 0 ] || fail "a cover before there is one"
magick -size 300x420 xc:'#ff00aa' "$work/c.png"
mv "$work/c.png" "$G/Lantern Road.png"
for _ in $(seq 25); do [ "$(cover)" -gt 0 ] && break; sleep 0.2; done
sleep 0.5
import -window root "$out/roms-01-cover.png"
# The picture itself is in the grid too (about a 0.7 share of its cell): remove it from the count.
both=$(cover)
rm "$G/Lantern Road.png"
for _ in $(seq 25); do [ "$(cover)" = 0 ] && break; sleep 0.2; done
[ "$(cover)" = 0 ] || fail "the cover stayed after its picture was deleted"
# In a folder of covers only the cartridge has it.
mkdir "$G/covers.new"
magick -size 300x420 xc:'#ff00aa' "$G/covers.new/Tidepool.png"
mv "$G/covers.new" "$G/covers"
for _ in $(seq 25); do [ "$(cover)" -gt 0 ] && break; sleep 0.2; done
sleep 0.5
one=$(cover)
import -window root "$out/roms-02-covers-folder.png"
[ "$one" -gt 300 ] || fail "the cover in covers/ isn't on the cartridge ($one pixels)"
[ "$both" -gt "$one" ] || fail "the picture and the cartridge together show less cover ($both) than the cartridge ($one)"
# The covers folder is watched as well: a cover deleted from it goes, one added to it comes.
rm "$G/covers/Tidepool.png"
for _ in $(seq 25); do [ "$(cover)" = 0 ] && break; sleep 0.2; done
[ "$(cover)" = 0 ] || fail "the cover stayed after it was deleted from covers/"
magick -size 300x420 xc:'#ff00aa' "$work/c.png"
mv "$work/c.png" "$G/covers/Tidepool.png"
for _ in $(seq 25); do [ "$(cover)" -gt 300 ] && break; sleep 0.2; done
[ "$(cover)" -gt 300 ] || fail "a cover added to covers/ didn't show"
echo "roms ok"
