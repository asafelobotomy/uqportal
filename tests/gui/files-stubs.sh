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
export PATH="$work/bin:$PATH"
