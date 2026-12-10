# Sourced by files.sh (step 24): GutCheck's Git menu (menuprovider.h, ProviderMenu, PlanPopup)
# with the stand-in provider from files-stubs.sh. A picked repo gets the submenu; Push is safe and
# runs at once; Commit all asks for a message, shows the preview and needs the repo's name typed.
# With git_dots on, the folder on show asks the provider for its repos' dots.
asked() { for _ in $(seq 25); do grep -q "$1" "$GIT_ASKED" 2>/dev/null && return 0; sleep 0.2; done; return 1; }
site="$HOME/Projects/site"
gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
    --method org.freedesktop.FileManager1.ShowItems "['file://$site']" '' >/dev/null
expect_title Projects "Show in folder didn't open Projects"
sleep 0.8
xdotool key shift+F10
asked "^menu $site\$" || fail "the Git menu didn't ask the provider about $site"
sleep 1
xdotool key Down Down Down Right # Open folder, Open in new tab, Git
sleep 0.6
shot 74-git-menu
xdotool key Down Down Return # the state line, Fetch, Push to GitHub
asked "^apply tok-push\$" || fail "Push didn't run its plan at once: $(cat "$GIT_ASKED")"
sleep 0.5
shot 75-git-pushed
echo "ok: a picked repo's Git menu pushed straight away (a safe step)"

xdotool key shift+F10
sleep 1.2
xdotool key Down Down Down Right Down Down Down Return # Commit all…
sleep 0.8
xdotool type "Fix the header"
xdotool key Return
asked "commit-all" || fail "Commit all wasn't planned: $(cat "$GIT_ASKED")"
sleep 1
shot 76-git-preview
grep -q "tok-commit" "$GIT_ASKED" && fail "Commit all ran before the name was typed"
xdotool type site
xdotool key Return # the typed name has the keyboard
asked "^apply tok-commit --confirm site\$" || fail "Commit all didn't run with the typed name: $(cat "$GIT_ASKED")"
echo "ok: Commit all asked for a message, showed the preview and ran once the repo's name was typed"

grep -q "^dots " "$GIT_ASKED" && fail "dots were asked for with git_dots off"
"$build/uqportal" config set git_dots true >/dev/null
asked "^dots $HOME/Projects\$" || fail "turning git_dots on didn't ask for the dots of Projects: $(cat "$GIT_ASKED")"
sleep 0.8
shot 77-git-dots
"$build/uqportal" config set git_dots false >/dev/null
echo "ok: with git_dots on, Projects asked GutCheck for its repos' dots"
