# uQportal

uQ's file picker and Open with dialog. Firefox, Brave, Chromium, Electron apps and every Flatpak
ask the desktop portal (xdg-desktop-portal) for their Open, Save and "Open with" dialogs. On uQ
those used to be GTK's; uQportal answers instead, in the uQ theme, and follows theme changes live.

![Open](docs/screenshots/2-open-search.png)

| Save | Open with |
|---|---|
| ![Save](docs/screenshots/3-save.png) | ![Open with](docs/screenshots/4-open-with.png) |
| ![Right-click menu](docs/screenshots/8-menu.png) | ![Rename](docs/screenshots/7-rename.png) |
| ![Grid of thumbnails](docs/screenshots/11-grid.png) | ![Search below the folder](docs/screenshots/16-search-below.png) |
| ![A name that is already there](docs/screenshots/17-conflict.png) | ![A copy in progress](docs/screenshots/18-progress.png) |
| ![Recent](docs/screenshots/15-recent.png) | ![A network drive that went away](docs/screenshots/10-dead-mount.png) |

## What it does

- **Open**: one file, many (Ctrl and Shift click), or a folder. Type to search the folder, or
  type `/` or `~` for a location with Tab completion. The app's file type filters are a
  drop-down. Pictures and text files get a preview.
- **Save** and **Save files**: the suggested name with its extension left alone, Replace
  before overwriting, New folder (Ctrl+Shift+N), and the name's extension follows the chosen
  file type.
- **Everything a file manager window does**: right-click (or the Menu key) for Open in default
  app, Cut, Copy, Paste, Copy path, Rename (F2), Move to trash (Delete), Undo (Ctrl+Z), New folder, New file,
  Select all (Ctrl+A) and Add to bookmarks (Ctrl+D). Copy and paste use the system clipboard in
  the forms Dolphin, Nautilus and Thunar use, so files go back and forth between them.
- **Safe file jobs**: pasting onto a name that is already there asks first (Replace, Keep
  both or Skip; Replace sends the old one to the trash), a long copy shows its progress with
  Stop, and Ctrl+Z undoes a copy, move, rename, new file or folder, or move to trash.
- **Thumbnails and a grid**: pictures, and videos or documents that have a thumbnailer, in the
  list or a grid (Ctrl+1, Ctrl+2), from the cache Dolphin, Nautilus and Thunar share
  (`~/.cache/thumbnails`), so what they have seen shows at once.
- **Never freezes**: folders load in the background, the first rows at once. A network drive
  that has gone away (NFS, SMB, sshfs, rclone…) says it is waiting while the rest of the dialog
  keeps working, the way KDE's and GTK's pickers don't.
- **Search below**: two or more letters in the search box also find files in the folders below.
- **Drag and drop**: drag files out to any app, or drop one on the dialog to pick it.
- **Recent**: the files apps used lately, newest first (Open dialogs).
- It opens at the size it was last left at.
- **Open with**: the apps the portal offers, the last one used first and picked, with search.
- The side list has Home, your user folders, the bookmarks Dolphin, Nautilus and Thunar share
  (`~/.config/gtk-3.0/bookmarks`) and your drives: a click mounts one that isn't mounted yet
  (an encrypted drive asks for its passphrase), and each has an eject button.
- Each app opens where it last picked a file (or always in Home). Show hidden files (Ctrl+H),
  sort order, folders first and previews are remembered for every app.
- Keys: Enter, Esc, Backspace or Alt+Up (up a folder), Alt+Left (back), Ctrl+L (location).

## Use it

```sh
uqportal enable     # apps that ask the portal get uQ's dialogs (Bindle does this on uQ)
uqportal disable    # back to the dialogs they used before
uqportal status
uqportal config set show_hidden true
```

`enable` adds two lines to `~/.config/xdg-desktop-portal/<desktop>-portals.conf` (for uQ,
`hyprland-portals.conf`), keeping everything else in the file, and restarts xdg-desktop-portal.
`disable` takes them away again. On uQ, Settings › Apps › File picker has the same switches.

Firefox outside Flatpak only asks the portal when `GTK_USE_PORTAL=1` is set (or its
`widget.use-xdg-desktop-portal.file-picker` is 1); uQ sets that for its session.

## Build

Qt 6.9 or newer (Core, Gui, DBus, Qml, Quick, QuickControls2).

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
node --test 'tests/**/*.test.mjs'
sh tests/gui/smoke.sh build shots    # Xvfb, dbus, xdotool, gdbus, python-gobject
```

The AUR package is `uqportal`. Problems are logged with uQ's codes (`uqctl explain UQPORTAL-001`).
