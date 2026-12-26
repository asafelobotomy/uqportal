# uQportal

uQ's file manager, file picker and Open with dialog.

![The file manager](docs/screenshots/33-drag-onto-folder.png)

`uqportal` (uQportal in the launcher) opens the file manager: tabs, two folders side by side, a
list with a Type column or a grid of thumbnails, search as you type (also inside files), Open
with, apps' right-click entries (Dolphin's service menus), network places, drives you can mount,
eject and format, the trash, archives, drag onto a folder to move, safe copies with progress and
Undo, and "Show in folder" for other apps (D-Bus starts uQportal for it when it isn't open). It
does what Dolphin is used for day to day. To open folders in it from other apps, make it the
default for folders: `xdg-mime default io.github.asafelobotomy.uqportal.files.desktop inode/directory`.

The picker is the same folder view, shown to apps that ask for a file. Firefox, Brave, Chromium, Electron apps and every Flatpak
ask the desktop portal (xdg-desktop-portal) for their Open, Save and "Open with" dialogs. On uQ
those used to be GTK's; uQportal answers instead, in the uQ theme, and follows theme changes live.

![Open](docs/screenshots/2-open-search.png)

| Save | Open with |
|---|---|
| ![Save](docs/screenshots/3-save.png) | ![Open with](docs/screenshots/4-open-with.png) |
| ![Right-click menu](docs/screenshots/8-menu.png) | ![Rename](docs/screenshots/7-rename.png) |
| ![Grid of thumbnails](docs/screenshots/11-grid.png) | ![Search below the folder](docs/screenshots/16-search-below.png) |
| ![A name that is already there](docs/screenshots/17-conflict.png) | ![A copy in progress](docs/screenshots/18-progress.png) |
| ![The trash](docs/screenshots/36-trash-menu.png) | ![Properties](docs/screenshots/38-properties.png) |
| ![Two folders side by side](docs/screenshots/47-split.png) | ![New from template](docs/screenshots/43-new-from-template.png) |
| ![Open with, in the right-click menu](docs/screenshots/40-open-with.png) | ![Apps' own entries](docs/screenshots/42-actions.png) |
| ![Recent](docs/screenshots/15-recent.png) | ![A network drive that went away](docs/screenshots/10-dead-mount.png) |

## What it does

- **Open**: one file, many (Ctrl and Shift click), or a folder. Type to search the folder, or
  type `/` or `~` for a location with Tab completion. The app's file type filters are a
  drop-down. Rest the pointer on a file or folder for a small preview card, as in Dolphin.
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
- **Thumbnails and a grid**: pictures, and videos or documents that have a thumbnailer
  (`ffmpegthumbnailer` for videos, `papers` or `evince` for PDFs), in the
  list or a grid (Ctrl+1, Ctrl+2), from the cache Dolphin, Nautilus and Thunar share
  (`~/.cache/thumbnails`), so what they have seen shows at once.
- **Dolphin's handy actions**: Copy to…, Move to…, Duplicate, Make a link and Paste as link;
  a filter bar (Ctrl+I, `*.jpg` works); Invert selection (Ctrl+Shift+A) and Select matching…;
  keys for apps' right-click entries.
- **Everyday file work**: links carry an arrow (a broken one a red mark); Redo (Ctrl+Shift+Z);
  what you paste is picked; a copy shows its speed and time left and can be paused; a folder
  meeting a folder of its name can be merged; Ctrl, Shift or Ctrl+Shift while dragging copies,
  moves or links, and a drag with the right button asks; a drag resting on a folder, tab or
  place opens it; a copied picture or text pastes as a file; folders say how many things they
  hold; a right click on Back lists where you have been, and the path bar's arrows list the
  folders beside each step.
- **Finding and naming**: the funnel beside the search box (Ctrl+Shift+F) narrows by kind, date and
  size and keeps saved searches; Star keeps files in a Starred place; F2 on several files can change
  case, add text or add each file's date; sort by ending or by when made; in the list a folder's
  arrow (or Right) opens it in place.
- **Look and know**: Properties gives a folder a colour or symbol and says what a picture, film,
  song or PDF holds (size, taken, camera, length, pages); Space plays films and songs and turns a
  PDF's pages; scripts have Run and Run in terminal; "Choose menu entries…" in a folder's menu
  takes entries you never use out of the right-click menus.
- **Devices and network**: "Open as a drive" mounts an .iso or .img file read-only; Network in the
  side list lists what the network announces and the folders connected before; Send to mails
  files or sends them to your other devices by Taildrop; Open with › Other app… offers every
  installed app, and Find an app… looks for one in bindaru.
- **Tabs and windows**: uQportal opens on last time's tabs, Ctrl+Shift+T reopens a closed
  tab, a tab's right-click menu duplicates it, moves it to a new window or closes the others,
  and Ctrl+N opens another window.
- **Games as cartridges, cards and discs**: a ROM shows as the thing it came on (uQ draws 65 of
  them, NES to Switch), and with a cover beside it, as that cartridge with the cover on its
  sticker. A cover is a picture with the game's name (`Game.png`, `Game-boxart.jpg`; the "(USA)"
  part may differ) in the same folder or in `covers`, `boxart`, `images`, `media`…, a `cover` or
  `folder` picture in the game's own folder, or romforge's, also inside its `.zip` files. A
  `.zip`, `.iso` or `.chd` is told by its folder's name (`SNES`, `psx`…) or the disc's own
  header. Nothing is looked up online.
- **Zoom, groups and columns**: Ctrl+wheel or Ctrl++ / Ctrl+- sizes the rows or thumbnails;
  the view menu's Group by puts files under headings (by date, type, size or first letter); right-click
  a heading to add Created, Owner or Permissions. With "Remember the view of each folder" on,
  each folder keeps its own list or grid, sort, groups and zoom.
- **The view menu and Settings**: the view, the window's layout and the zoom are icons in the view
  menu, with the sort and the groups under them. Everything chosen once and kept is in Settings
  (the gear, or Ctrl+,), the same settings as uQ Settings' Files page.
- **Folder sizes**: in the file manager each folder says how much space it uses, counted ten
  folders deep (`4.2 GB+` when there is more further down); Settings › Folder sizes counts
  fewer, everything, or nothing. Sorting by size uses it. Network drives aren't counted.
- **Never freezes**: folders load in the background, the first rows at once. A network drive
  that has gone away (NFS, SMB, sshfs, rclone…) says it is waiting while the rest of the dialog
  keeps working, the way KDE's and GTK's pickers don't.
- **Search below**: two or more letters in the search box also find files in the folders below.
- **Search inside files**: with "Search inside files too" on, three or more letters also find the
  text files holding them, each with the line found. No index: it reads when asked.
- **Drag and drop**: drag files out to any app, or drop one on the dialog to pick it.
- **Recent**: the files apps used lately, newest first (Open dialogs).
- It opens at the size it was last left at.
- **Open with**: the apps the portal offers, the last one used first and picked, with search.
- The side list has Home, your user folders, the bookmarks Nautilus and Thunar share
  (`~/.config/gtk-3.0/bookmarks`; Dolphin keeps its own; right-click one to rename or remove
  it) and your drives: a click mounts one that isn't mounted yet
  (an encrypted drive asks for its passphrase), each has an eject button and a bar for how full
  it is (the status line shows the folder's drive the same way). The list is in Dolphin's sections:
  Places, Remote, Recent, Devices and Removable devices. Changed today and Changed yesterday list
  the files in your home folder changed then.
  Right-click any place to hide it. In the file manager F7 shows the folder tree instead.
- Each app opens where it last picked a file (or always in Home). Show hidden files (Ctrl+H),
  sort order, folders first and previews are remembered for every app.
- Keys: Enter, Esc, Backspace or Alt+Up (up a folder), Alt+Left (back), Alt+Home (home),
  Ctrl+L (location), Shift+Delete (delete for good, after asking).
- **In the file manager too**: tabs (Ctrl+T, Ctrl+W, Ctrl+Tab, middle click a folder), forward
  (Alt+Right), reload (F5), drag onto a folder to move or copy, a Type column, and a status line
  with the selection's size and the drive's free space. Trash is a place with Restore, Delete
  for good and Empty trash, and Alt+Enter shows Properties (a folder's size is counted in the
  background; pages for the app that opens it, who may read and change it, and checksums). The right-click menu has Open with (and Always open with, which sets the default
  app for that kind of file) and Actions, the entries apps add for Dolphin (KDE service menus;
  with nothing selected, the folder's own), uQexec on Windows programs and Wine prefixes
  (install, run once or inside an installed app, add to the app menu, the prefix's C: drive and
  Windows tools; needs uQexec 0.1.7+), a Git submenu on a repo or the folder on show when
  GutCheck is installed (see Menu providers below), Open terminal here (Shift+F4; `$TERMINAL`, else
  the terminal chosen in uQ Settings), and New from template for the files in your Templates folder. Files dropped onto a place in the
  side list go into it. F3 shows two folders side by side (F6 switches sides). F2 with several
  things picked renames them together (swap text, or number them). Enter on an archive (or
  "Show what's inside") shows what it holds like a folder, without unpacking it, when no other
  app is set to open archives; Enter on a file in it opens it, and "Extract to…" takes out what
  is picked. Extract here unpacks an archive beside it; Compress packs what is picked into a zip, tar.gz, tar.zst, tar.xz or 7z.
  Network folders: type sftp://name@computer/folder or smb://computer/share in the location bar,
  or use Network in the side list (`gvfs-smb` is needed for shares).
- **Earlier versions** (right click, or Ctrl+E): what a file or folder was in the snapshots the
  drive keeps (snapper on Btrfs, or ZFS). Open one, copy it out beside today's, or put it back
  (today's goes to the trash; Ctrl+Z undoes it). A folder opens as it was, so a file deleted
  since can be brought back.
- **Preview on hover**: rest the pointer on a file or folder for a moment and a small card
  beside it shows a thumbnail (pictures, videos, PDFs) or the start of a text file, with the
  name, type, size, a picture's size in pixels or how much a folder holds, and when it changed.
  It goes when the pointer moves on, clicks or scrolls. Settings › "Preview on hover" turns it off.
- **Quick look**: Space shows the picked file large (pictures, text, thumbnails of videos and
  documents); the arrow keys go on to the next file, Enter opens it, Space or Esc closes.
- **Administrator's folders**: in /etc or /usr/share, New folder, Rename, Paste and Delete ask
  for the password and make just that change as administrator; the window never runs as root.

## Use it

```sh
uqportal            # the file manager, in your home folder
uqportal ~/Music    # … in a folder (each folder given gets a tab; a file is shown selected)
uqportal enable     # apps that ask the portal get uQ's dialogs (Bindle does this on uQ)
uqportal disable    # back to the dialogs they used before
uqportal status
uqportal config set show_hidden true
```

`enable` adds a line for each portal interface below to
`~/.config/xdg-desktop-portal/<desktop>-portals.conf` (the first name in `XDG_CURRENT_DESKTOP`),
keeping everything else in the file, and restarts xdg-desktop-portal. `disable` takes them away
again. On uQ, uQ's own `/usr/share/xdg-desktop-portal/uq-portals.conf` already sends all of them
to uQportal, so `enable` writes nothing (and removes a copy an older `enable` wrote, which would
hide uQ's later routing); only `disable` writes a file of yours, without uQportal's lines.
`status` counts uQportal as in use when the file picker and Open with go to it; interfaces a
newer uQportal added since `enable` last ran are listed in its `notRouted` until `enable` runs
again. On uQ, Settings › Apps › Files has the same switches, and the file manager's own (open with one click, ask before moving to the trash).

### Portal interfaces

`uq.portal` (the backend `org.freedesktop.impl.portal.desktop.uq`) lists:

- `org.freedesktop.impl.portal.FileChooser` (version 4): Open, Save and Save several files.
- `org.freedesktop.impl.portal.AppChooser` (version 2): Open with.
- `org.freedesktop.impl.portal.Access`: permission questions, such as an app asking for the
  camera or the location. Deny holds the keyboard, so Enter never grants by accident.
- `org.freedesktop.impl.portal.Email`: "Send by email" opens your default mail app (the one for
  `mailto:` links) with the message and its attachments filled in. Thunderbird gets them through
  `-compose`; other apps through a `mailto:` link with `attach=`.
- `org.freedesktop.impl.portal.Account`: an app asking for your name and picture. They come from
  AccountsService (or your account's full name and `~/.face`); you can change the name or leave
  the picture out before sharing.
- `org.freedesktop.impl.portal.DynamicLauncher` (version 1, application and web app launchers):
  an app's "Install as app" shows the launcher's icon and name (which you can change) and, for a
  web app, its address. xdg-desktop-portal writes the launcher itself. GNOME Software and GNOME
  Web may add launchers without asking, since they ask in their own window; every other app asks.
- `org.freedesktop.impl.portal.Print`: the print window for apps that print through the portal
  (Flatpak apps, and GTK apps that use it): the printers CUPS has, or a PDF, PostScript or SVG
  file, with copies, pages, pages per sheet, paper, orientation, two-sided and colour where the
  printer offers them. The app lays the pages out; uQportal hands the job to CUPS.

Firefox outside Flatpak only asks the portal when `GTK_USE_PORTAL=1` is set (or its
`widget.use-xdg-desktop-portal.file-picker` is 1); uQ sets that for its session.

## Build

Qt 6.9 or newer (Core, Gui, DBus, Qml, Quick, QuickControls2), GLib (GIO) and libcups.

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
node --test 'tests/**/*.test.mjs'
sh tests/gui/smoke.sh build shots    # Xvfb, dbus, xdotool, gdbus, python-gobject
```

The AUR package is `uqportal`. Problems are logged with uQ's codes (`uqctl explain UQPORTAL-001`).

## Menu providers

Another app can add one submenu to the file manager's right-click menu for folders: a picked
folder that is a git repo, or the folder on show. GutCheck's **Git** menu is the first (fetch,
pull and push run at once; anything else shows a preview first, and a risky step asks you to type
the repo's name). The app installs `/usr/share/uqportal/menus/<id>.menu`:

```ini
[uQportal Menu]
Name=Git
Icon=vcs-normal
Menu=/usr/bin/gutcheck --cli menu %f --json
Plan=/usr/bin/gutcheck --cli plan %f %a --json
Apply=/usr/bin/gutcheck --cli apply %t --json
ApplyConfirm=/usr/bin/gutcheck --cli apply %t --confirm %c --json
Open=/usr/bin/gutcheck
```

Every program is under /usr, no shell runs, and only whole arguments are filled in: `%f` the
folder, `%a` the chosen action as JSON, `%t` the plan's token, `%c` the name typed to confirm.
An optional `Dots=` command (`%f` the folder on show) answers each repo's state for the folder
dots (`git_dots`, off by default). Each command answers JSON on stdout; the shapes are in `src/core/menuprovider.h`. An apply answer
may add a `note` (shown with "Done") and `warnings` (shown as a problem): GutCheck uses them to
pass on oysterAV's check of a fresh clone.

