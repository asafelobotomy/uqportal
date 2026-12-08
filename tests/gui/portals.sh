# Sourced by smoke.sh (it uses smoke.sh's call, window, fail, $here, $repo and $work).
# `portals_direct`: the portal dialogs past the file picker and Open with, called on uqportal's
# own bus name with real key presses. `portals_through_xdp`: xdg-desktop-portal, routed to
# uqportal, offers the portals that need them.

access_call() { # token
    call org.freedesktop.impl.portal.Access.AccessDialog "/org/freedesktop/portal/desktop/request/1_1/$1" \
        org.mozilla.firefox '' 'Allow Firefox to use the camera?' 'Firefox wants to use your camera.' \
        'You can change this later in Settings.' \
        "{'grant_label': <'Share camera'>, 'icon': <'camera-web-symbolic'>, 'choices': <[('remember', 'Remember for this app', @a(ss) [], 'false')]>}"
}
# A mail app that writes what it was started with to $work/mail.out, the default for mailto:.
fake_mailer() {
    mkdir -p "$work/bin" "$XDG_DATA_HOME/applications"
    printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/mail.out"\n' "$work" > "$work/bin/fake-mail"
    chmod +x "$work/bin/fake-mail"
    printf '[Desktop Entry]\nType=Application\nName=Fake Mail\nExec=%s/bin/fake-mail %%u\nMimeType=x-scheme-handler/mailto;\n' \
        "$work" > "$XDG_DATA_HOME/applications/fake-mail.desktop"
    printf '[Default Applications]\nx-scheme-handler/mailto=fake-mail.desktop\n' > "$XDG_CONFIG_HOME/hyprland-mimeapps.list"
    rm -f "$work/mail.out"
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

# 12. Email: no window; the default mailto: app starts with the message as a mailto: URI.
fake_mailer
call org.freedesktop.impl.portal.Email.ComposeEmail /org/freedesktop/portal/desktop/request/1_1/e1 org.example.app '' \
    "{'addresses': <['ann@example.org']>, 'subject': <'Q3 numbers'>, 'attachments': <['$HOME/Documents/letter.odt']>}" \
    > "$work/email.out"
grep -q "^(uint32 0, " "$work/email.out" || fail "ComposeEmail answered $(cat "$work/email.out")"
for _ in $(seq 25); do [ -s "$work/mail.out" ] && break; sleep 0.2; done
grep -q "^mailto:ann@example.org?subject=Q3%20numbers&attach=file%3A%2F%2F" "$work/mail.out" \
    || fail "the mail app got: $(cat "$work/mail.out" 2>/dev/null)"
echo "ok: ComposeEmail started the default mail app with the message and the attachment"

# 13. Account: the name can be changed before it is shared.
call org.freedesktop.impl.portal.Account.GetUserInformation /org/freedesktop/portal/desktop/request/1_1/u1 \
    org.example.app '' "{'reason': <'To sign your recipes.'>}" > "$work/account.out" &
caller=$!
window 'Share your details' 22-account
xdotool key ctrl+a
xdotool type --delay 40 'Ann Tester'
xdotool key Return
wait $caller || fail "GetUserInformation call failed"
grep -q "^(uint32 0, .*'name': <'Ann Tester'>" "$work/account.out" || fail "GetUserInformation answered $(cat "$work/account.out")"
echo "ok: GetUserInformation shared the name as changed"

# 14. DynamicLauncher: the name can be changed, the icon goes back as it came; a web app shows
#     its address; only GNOME Software and GNOME Web get an install token.
icon_v="<('bytes', <@ay [$(od -An -tu1 -v "$repo/icons/io.github.asafelobotomy.uqportal.svg" | tr -s ' \n' ',' | sed 's/^,//;s/,$//')]>)>"
call org.freedesktop.impl.portal.DynamicLauncher.PrepareInstall /org/freedesktop/portal/desktop/request/1_1/l1 \
    org.example.Browser '' 'Maps' "$icon_v" '{}' > "$work/launcher.out" &
caller=$!
window 'Add to your apps' 24-launcher
xdotool key ctrl+a
xdotool type --delay 40 'My maps'
xdotool key Return
wait $caller || fail "PrepareInstall call failed"
grep -q "^(uint32 0, .*'name': <'My maps'>" "$work/launcher.out" && grep -q "'icon': <<('bytes', <\[byte 0x3c" "$work/launcher.out" \
    || fail "PrepareInstall answered $(cut -c1-300 "$work/launcher.out")"
echo "ok: PrepareInstall: the name as changed, the icon as it came"
call org.freedesktop.impl.portal.DynamicLauncher.PrepareInstall /org/freedesktop/portal/desktop/request/1_1/l2 \
    org.example.Browser '' 'Maps' "$icon_v" "{'launcher_type': <uint32 2>, 'target': <'https://maps.example.org/'>}" > "$work/webapp.out" &
caller=$!
window 'Install this web app' 25-webapp
xdotool key Escape
wait $caller || fail "PrepareInstall call failed"
grep -q "^(uint32 1, " "$work/webapp.out" || fail "Esc on a web app answered $(cut -c1-200 "$work/webapp.out")"
echo "ok: PrepareInstall: a web app, Esc cancels"
[ "$(call org.freedesktop.impl.portal.DynamicLauncher.RequestInstallToken org.mozilla.firefox '{}')" = "(uint32 2,)" ] \
    && [ "$(call org.freedesktop.impl.portal.DynamicLauncher.RequestInstallToken org.gnome.Epiphany '{}')" = "(uint32 0,)" ] \
    || fail "RequestInstallToken gave the wrong apps a token"
got=$(gdbus call --session --dest org.freedesktop.impl.portal.desktop.uq --object-path /org/freedesktop/portal/desktop \
    --method org.freedesktop.DBus.Properties.Get org.freedesktop.impl.portal.DynamicLauncher SupportedLauncherTypes)
[ "$got" = "(<uint32 3>,)" ] || fail "SupportedLauncherTypes is $got"
echo "ok: RequestInstallToken only for GNOME Web and Software; SupportedLauncherTypes 3"

# 15. Print: with no printers it prints to a file; Esc cancels, and Return answers the app's own
#     settings for the file in Documents, with a token for the Print that follows.
print_call() { # token
    call org.freedesktop.impl.portal.Print.PreparePrint "/org/freedesktop/portal/desktop/request/1_1/$1" \
        org.example.Editor '' 'Smoke' "{'n-copies': <'2'>}" "{'Name': <'na_letter'>}" '{}'
}
print_call p1 > "$work/print1.out" &
caller=$!
window 'Print.*Smoke' 27-print
xdotool key Escape
wait $caller || fail "PreparePrint call failed"
grep -q "^(uint32 1, " "$work/print1.out" || fail "Esc on the print window answered $(cut -c1-200 "$work/print1.out")"
print_call p2 > "$work/print2.out" &
caller=$!
window 'Print.*Smoke' 28-print-to-file
xdotool key Return
wait $caller || fail "PreparePrint call failed"
for want in "^(uint32 0, " "'printer': <'Print to File'>" "'n-copies': <'2'>" "'paper-format': <'na_letter'>" \
    "'output-uri': <'file://$HOME/Documents/Smoke.pdf'>" "'token': <uint32 [1-9]"; do
    grep -q "$want" "$work/print2.out" || fail "PreparePrint answered no $want: $(cut -c1-600 "$work/print2.out")"
done
echo "ok: PreparePrint: Esc cancels; Return answers the app's settings, to a file, with a token"
}

portals_through_xdp() {
    got=$(python3 "$here/portal-client.py" exports Camera Location Email Account DynamicLauncher Print | tr '\n' ' ')
    case "$got" in
    *Camera*Email*Account*DynamicLauncher*Print*) echo "ok: xdg-desktop-portal offers $got through uqportal" ;;
    *) fail "xdg-desktop-portal offers only: $got" ;;
    esac
    fake_mailer
    [ "$(python3 "$here/portal-client.py" email bob@example.org Hello)" = 0 ] || fail "Email through the portal failed"
    for _ in $(seq 25); do [ -s "$work/mail.out" ] && break; sleep 0.2; done
    grep -q "^mailto:bob@example.org?subject=Hello" "$work/mail.out" || fail "through the portal the mail app got: $(cat "$work/mail.out" 2>/dev/null)"
    echo "ok: Email through xdg-desktop-portal started the mail app"
    python3 "$here/portal-client.py" account 'To sign your recipes.' > "$work/acc2.out" &
    client=$!
    window 'Share your details' 23-account-through-portal
    xdotool key Return
    wait $client || true
    grep -q "^0 " "$work/acc2.out" || fail "Account through the portal answered $(cat "$work/acc2.out")"
    echo "ok: Account through xdg-desktop-portal: $(cat "$work/acc2.out")"
    python3 "$here/portal-client.py" launcher Maps "$repo/icons/io.github.asafelobotomy.uqportal.svg" smoke-maps > "$work/launch2.out" &
    client=$!
    window 'Add to your apps' 26-launcher-through-portal
    xdotool key Return
    wait $client || true
    grep -q "^0 Maps" "$work/launch2.out" || fail "DynamicLauncher through the portal answered $(cat "$work/launch2.out")"
    find "$XDG_DATA_HOME/xdg-desktop-portal/applications" -name '*smoke-maps.desktop' | grep -q . \
        || fail "xdg-desktop-portal wrote no launcher: $(ls -R "$XDG_DATA_HOME/xdg-desktop-portal" 2>&1)"
    echo "ok: DynamicLauncher through xdg-desktop-portal: confirmed here, installed by the portal"
    printf '%%PDF-1.4 smoke\n' > "$work/doc.pdf"
    python3 "$here/portal-client.py" print "$work/doc.pdf" Letter > "$work/print3.out" &
    client=$!
    window 'Print.*Letter' 29-print-through-portal
    xdotool key Return
    wait $client || true
    grep -q "^0 0 Print to File" "$work/print3.out" || fail "Print through the portal answered $(cat "$work/print3.out")"
    cmp -s "$work/doc.pdf" "$HOME/Documents/Letter.pdf" || fail "Print to file wrote: $(ls -l "$HOME/Documents")"
    echo "ok: Print through xdg-desktop-portal: prepared here, the app's document written to the file"
}
