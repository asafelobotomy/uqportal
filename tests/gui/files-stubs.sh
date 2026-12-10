# Sourced by files.sh: the stub apps its checks open files with. Each writes down what it was
# started with under $work. Needs $work and $XDG_DATA_HOME, $XDG_CONFIG_HOME set.
# The app that opens text files: it writes down what it was started with.
cat > "$work/bin/stub-editor" <<EOF
#!/bin/sh
printf '%s\n' "\$@" > "$work/opened"
EOF
chmod +x "$work/bin/stub-editor"
cat > "$XDG_DATA_HOME/applications/stub-editor.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Stub editor
Exec=$work/bin/stub-editor %f
MimeType=text/plain;
EOF
printf '[Default Applications]\ntext/plain=stub-editor.desktop\n' > "$XDG_CONFIG_HOME/mimeapps.list"
# A second app for text files, and an app's own right-click entry (a KDE service menu).
cat > "$work/bin/stub-viewer" <<EOF
#!/bin/sh
printf '%s\n' "\$@" > "$work/viewed"
EOF
chmod +x "$work/bin/stub-viewer"
cat > "$XDG_DATA_HOME/applications/stub-viewer.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Stub viewer
Exec=$work/bin/stub-viewer %U
MimeType=text/plain;
EOF
cat > "$work/bin/stub-scan" <<EOF
#!/bin/sh
printf '%s\n' "\$@" > "$work/scanned"
EOF
chmod +x "$work/bin/stub-scan"
mkdir -p "$XDG_DATA_HOME/kio/servicemenus"
cat > "$XDG_DATA_HOME/kio/servicemenus/stub-scan.desktop" <<EOF
[Desktop Entry]
Type=Service
MimeType=text/plain;
Actions=scan;
[Desktop Action scan]
Name=Scan with Stub
Exec=$work/bin/stub-scan %F
EOF
chmod +x "$XDG_DATA_HOME/kio/servicemenus/stub-scan.desktop"
# The terminal: it writes down the folder it was started in and what it was given.
cat > "$work/bin/stub-term" <<EOF
#!/bin/sh
{ pwd; printf '%s\n' "\$@"; } > "$work/terminal"
EOF
chmod +x "$work/bin/stub-term"
export TERMINAL="$work/bin/stub-term"
export PATH="$work/bin:$PATH"
# oysterAV's command, as uQportal asks it about a folder: Incoming holds one flagged file, was
# scanned yesterday and is watched; every other folder is clean and was never scanned.
mkdir -p "$HOME/Incoming/Installers"
echo x > "$HOME/Incoming/setup.exe"; echo x > "$HOME/Incoming/holiday.txt"; echo x > "$HOME/Incoming/Installers/tool.bin"
cat > "$work/bin/oyst-cli" <<EOF
#!/bin/sh
echo "\$*" >> "$work/oyst-asked"
case "\$3" in
"$HOME/Incoming") echo '{"ok": true, "watched": true, "last_scan": {"job_id": "j", "finished_at": "2026-12-03T09:30:00", "clean": false}, "flagged": [{"path": "$HOME/Incoming/setup.exe", "threat": "Win.Test.EICAR_HDB-1"}, {"path": "$HOME/Incoming/Installers/tool.bin", "threat": "X"}]}' ;;
*) echo '{"ok": true, "watched": false, "last_scan": null, "flagged": []}' ;;
esac
EOF
chmod +x "$work/bin/oyst-cli"
# Letters, for the search inside files: one file named for the word, one holding it, one below.
mkdir -p "$HOME/Letters/Drafts"
echo "plots 1 to 40" > "$HOME/Letters/allotment map.txt"
printf 'Dear council,\n\nI am writing about the allotment gate on Mill Lane.\n' > "$HOME/Letters/to the council.txt"
printf '# Reply\n\nThe allotment committee meets on Tuesday.\n' > "$HOME/Letters/Drafts/reply.md"
echo "milk, eggs" > "$HOME/Letters/shopping.txt"
# uQexec: a stand-in that writes down what it was asked, and one uQexec app ("Seven", with a
# Wine prefix). files-uqexec.sh adds a Windows installer to Downloads.
cat > "$work/bin/uqexec" <<EOF
#!/bin/sh
printf '%s\n' "\$*" > "$work/uqexec-asked"
[ "\$1" = entry-add ] && echo 'Added entry 1: Seven GUI'
exit 0
EOF
chmod +x "$work/bin/uqexec"
export UQPORTAL_UQEXEC="$work/bin/uqexec"
seven="$XDG_DATA_HOME/uqexec/apps/seven"
mkdir -p "$seven/prefix/drive_c/Program Files/Seven"
printf '{"id": "seven", "name": "Seven"}\n' > "$seven/app.json"
printf 'WINE REGISTRY Version 2\n' > "$seven/prefix/system.reg"
printf 'MZ' > "$seven/prefix/drive_c/Program Files/Seven/7zG.exe"
# GutCheck's Git menu (menuprovider.h): a stand-in provider that writes down what it was asked
# and answers in the contract's JSON. files-git.sh drives it.
mkdir -p "$work/menus"
cat > "$work/bin/gutcheck" <<'EOS'
#!/bin/sh
printf '%s\n' "$*" >> "$GIT_ASKED"
case "$1" in
menu) echo '{"ok":true,"state":"main · 1 to push · 2 changed","entries":[{"id":"fetch","label":"Fetch","kind":"plan","action":{"type":"fetch"},"safe":true},{"id":"push","label":"Push to GitHub","kind":"plan","action":{"type":"push"},"safe":true},{"id":"commit-all","label":"Commit all…","kind":"plan","action":{"type":"commit-all"},"needs":[{"name":"message","label":"Commit message"}]},{"id":"merge:feat","label":"Merge feat into main","kind":"plan","action":{"type":"merge-branch","branch":"feat"},"group":"Merge"},{"id":"open","label":"Open in GutCheck","kind":"open"}]}' ;;
plan) case "$3" in
    *push*) echo '{"ok":true,"title":"Push main to GitHub","commands":["git push origin main"],"warnings":[],"token":"tok-push","safe":true}' ;;
    *commit-all*) echo '{"ok":true,"title":"Commit all changes on main","commands":["git add -A","git commit -m '"'"'Fix the header'"'"'"],"warnings":["Files to be committed:\n M index.html\n?? logo.svg"],"undo":"git reset --soft HEAD~1","confirmName":"site","token":"tok-commit","safe":false}' ;;
    *) echo '{"ok":false,"error":"Nothing to fetch: this repo has no remotes."}'; exit 1 ;;
    esac ;;
apply) echo '{"ok":true,"steps":[{"cmd":"x","ok":true}]}' ;;
dots) echo '{"ok":true,"repos":{"site":{"state":"changed"},"api":{"state":"ahead"},"notes":{"state":"clean"},"old-shop":{"state":"conflict"}}}' ;;
esac
EOS
chmod +x "$work/bin/gutcheck"
export GIT_ASKED="$work/git-asked" UQPORTAL_MENUS="$work/menus"
printf '[uQportal Menu]\nName=Git\nMenu=%s menu %%f\nPlan=%s plan %%f %%a\nApply=%s apply %%t\nApplyConfirm=%s apply %%t --confirm %%c\nOpen=%s open %%f\nDots=%s dots %%f\n' \
    "$work/bin/gutcheck" "$work/bin/gutcheck" "$work/bin/gutcheck" "$work/bin/gutcheck" "$work/bin/gutcheck" "$work/bin/gutcheck" > "$work/menus/gutcheck.menu"
mkdir -p "$HOME/Projects/site/.git" "$HOME/Projects/api/.git" "$HOME/Projects/notes/.git" "$HOME/Projects/old-shop/.git" "$HOME/Projects/sketches"
