# Sourced by smoke.sh (it uses smoke.sh's call, window, fail, $here and $work).
# `portals_direct`: the portal dialogs past the file picker and Open with, called on uqportal's
# own bus name with real key presses. `portals_through_xdp`: xdg-desktop-portal, routed to
# uqportal, offers the portals that need them.

access_call() { # token
    call org.freedesktop.impl.portal.Access.AccessDialog "/org/freedesktop/portal/desktop/request/1_1/$1" \
        org.mozilla.firefox '' 'Allow Firefox to use the camera?' 'Firefox wants to use your camera.' \
        'You can change this later in Settings.' \
        "{'grant_label': <'Share camera'>, 'icon': <'camera-web-symbolic'>, 'choices': <[('remember', 'Remember for this app', @a(ss) [], 'false')]>}"
}
portals_direct() {
# 11. Access: Deny holds the keyboard; the choice's answer comes back with a grant.
access_call a1 > "$work/access1.out" &
caller=$!
window 'Allow Firefox to use the camera' 20-access
xdotool key Return
wait $caller || fail "AccessDialog call failed"
grep -q "^(uint32 1, " "$work/access1.out" || fail "Enter on the question answered $(cat "$work/access1.out")"
echo "ok: AccessDialog: Enter denies (Deny holds the keyboard)"
access_call a2 > "$work/access2.out" &
caller=$!
window 'Allow Firefox to use the camera' 21-access-choice
xdotool key shift+Tab space Tab Tab Return
wait $caller || fail "AccessDialog call failed"
grep -q "^(uint32 0, {'choices': <\[('remember', 'true')\]>})" "$work/access2.out" \
    || fail "granting answered $(cat "$work/access2.out")"
echo "ok: AccessDialog: granted with the choice ticked"
}

portals_through_xdp() {
    got=$(python3 "$here/portal-client.py" exports Camera Location | tr '\n' ' ')
    case "$got" in
    *Camera*) echo "ok: xdg-desktop-portal offers Camera with uqportal's Access ($got)" ;;
    *) fail "xdg-desktop-portal offers none of Camera, Location: $got" ;;
    esac
}
