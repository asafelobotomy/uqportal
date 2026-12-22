# Agent notes for uQportal

The name people read is “uQportal” (README, help text, Settings, problem texts); the command,
package, repo, paths and ids stay lowercase `uqportal`.

| Path | What |
|---|---|
| `src/core/` | `uqportal_core`: no window. `request` (options vardict → Request, results vardict, the D-Bus struct types), `access` (an Access question and its results), `email` (ComposeEmail → the mail app's command), `account` (who the user is, for Account), `launcher` (DynamicLauncher: the icon, the results, which apps get an install token), `printsettings` (Print: what the print window chose as GtkPrintSettings, GtkPageSetup and CUPS options; the tokens), `cupsprint` (libcups: the printers, sending a job, Print to file), `portalconf` (portals.conf text), `config` (settings, last folder per app), `apps` (desktop entries), `places` (side list, typed paths, New folder), `foldermodel` (the list; its order and lookups in `sorting.cpp`; a reload after a change on disk is not `fresh`, so `rowmodel` changes rows in place and the view keeps its place, and `revision` tells delegates to read their row again), `groups` (Group by: each file's heading), `rowmodel` (the list's screen rows: files cut per row and per group), `views` (`App.views`: view settings per folder or from the config), `folderloader` (reads a folder on a thread pool, in batches), `romart` (games' pictures: which system a file is for, where its cover is, the cover put into the `art` layer of uQ's `uq-rom-*` drawing; made in `thumbprovider`, kept out of the thumbnail cache) with `romfile` (what a disc header says, pictures inside a game's file), `mounts` (network/autofs paths from mountinfo, `probe` with a time limit), `transfer` (copy/move into a folder: part names, clash hook, Steps; copy_file_range first, read/write where the kernel can't), `journal` (undo of Steps, trash and restore), `jobs` (the queue QML uses as `App.jobs`: progress, conflict, Cancel, Undo), `drivelist` (which UDisks2 block devices are drives, their names and error sentences; plain data) and `drives` (`App.drives`: the UDisks2 calls, all asynchronous), `trash` (the trashes as one place, home and other local drives: dirs, list, originals, erase, empty), `props` (Properties: facts, access changes, checksums and a cancellable size count), `changed` (the Changed today/yesterday places), `dirtree` (the folder tree's model, F7), `desktopfile` (desktop-entry groups, localised keys, lists), `execline` (Exec lines: KDE-style quoting, field codes, starting), `terminal` (which terminal: `$TERMINAL`, `xdg-terminals.list`, a built-in list; its command and folder flags), `mimeapps` (mimeapps.list: the apps for a type, the default, setting it), `servicemenus` (KDE service menus that apply to a selection), `menuprovider` (`App.menus`: other apps' submenus for folders from `/usr/share/uqportal/menus/*.menu`, GutCheck's Git menu first; `UQPORTAL_MENUS` names another folder and allows programs outside /usr, for tests), `winapps` (`App.windows`: uQexec's submenu for one Windows program or Wine prefix, each entry a `uqexec` command or a folder to open; `UQPORTAL_UQEXEC` names another program, "" = not installed), `opener` (`App.opener`: open, Open with, set default, run an action, keys for actions in `~/.config/uqportal/action-keys`), `cli`, `launch` (what a command line asks for: file manager, service or subcommand). Tests in `tests/core` use only this |
| `src/ui/service` | the backend on the bus: a QDBusVirtualObject at /org/freedesktop/portal/desktop (FileChooser, AppChooser, Request.Close, Properties); each later interface in its own `service_<name>.cpp` (Access, Email, Account, DynamicLauncher, Print; `propertiesOf` has their properties), opening its window through `Service::ask`. A new interface also goes into `data/uq.portal`, `conf::interfaces` (never `conf::core`), the README's list and `tests/gui/portals.sh` |
| `src/ui/dialogs` | one QML engine; a window per request with a `Ctl` it answers through; the `App` singleton |
| `src/ui/manager` | the file manager windows (Ctrl+N, a tab moved out; `files` in QML: `openWindow`, `saveSession`/`session` for `restore_tabs`), all in one process holding the bus name `io.github.asafelobotomy.uqportal.files` (a second run forwards its paths), and org.freedesktop.FileManager1; D-Bus starts `uqportal --daemon` for that name, which waits without a window until a call asks for one (`tests/gui/files-activation.sh`) |
| `qml/` | the windows: `FileDialog` (picker) and `Manager` (file manager, app id `…uqportal.files` so uQ's float rule for the picker doesn't catch it) share `Pane` (one folder: navigation, selection, the list, `ParentColumns` for View › Folder columns), `TopBar`, `Sidebar` (with `FolderTree`, capacity bars, hidden places), `PropsPopup` (with `PropsAccess`, `PropsSums`), `HoverTip` (the preview on hover), `TabSession` (closed tabs, the tab menu, last time's tabs), `MoreActions` (Copy to/Move to, Duplicate, links, invert, Select matching, filter bar key, action keys with `ActionKeysPopup`), `SpecialMenus` (the trash's and an archive's menus), `FileActions`, `JobBar`. A shared part asks its window only through `host`/`dialog` (`manager`, `openLabel`, `rowClicked`, `rowActivated`, `dropped`, `typeAhead`, `problem`). Inside a tab's delegate an id named like an Item property (`top`) resolves to the property: go through `win`; pure helpers in `qml/logic.js` (Node-tested in `tests/logic`) |
| `uq/pages/uqportal` | the uQ Settings page (uq_api 2); every command is a `uqportal` subcommand |
| `data/` | `uq.portal`, the D-Bus activation files (the portal, FileManager1), the systemd user unit, the picker's hidden desktop file and the file manager's launcher entry (`….files.desktop`) |

Rules: every reply to the portal waits for the window (`setDelayedReply`), and every request ends
exactly once (`Ctl::finish`). Read a vardict with `vardict()`, never `qdbus_cast<QVariantMap>`
directly on arguments you keep. Theme icons load synchronously (`image://icon`). Anything uqportal starts goes through `execline::start`/`detach` (never `QProcess::startDetached` or `QDesktopServices`), so it gets `execline::environment()`: without the service's own `QT_NO_XDG_DESKTOP_PORTAL` (`keepToSelf`). A field code inside the script of `sh -c "…"` is shell-quoted for where it lands (`execline::fillCodes` for thumbnailers). Read a file's content only when `QFileInfo::isFile()` (a FIFO blocks `open()`). The service sets
QT_NO_XDG_DESKTOP_PORTAL so Qt never asks the portal frontend about the backend itself. Never stat a path on the window's thread without `mounts::probe` (a dead network mount hangs a
stat for minutes). Keep files
under 400 lines of code (`scripts/check-loc.sh`).

Verify: `cmake --build build && ctest --test-dir build && node --test 'tests/**/*.test.mjs' &&
QT_QPA_PLATFORM=offscreen qmltestrunner -import tests/uq/stub -input tests/uq/tst_page.qml &&
sh tests/gui/smoke.sh build shots && sh tests/gui/files.sh build shots` (files.sh drives the file manager window; its row positions assume the tab strip is showing; `ONLY_PORTAL=1` runs only the xdg-desktop-portal check,
`SMOKE_TRACE=1` traces it; `SMOKE_DEAD_MOUNT=/mnt/nas SMOKE_DEAD_PID=<sshfs pid>` adds the
dead-network-mount check: mount a local sshfs, the script freezes it with SIGSTOP).

Release: bump `VERSION` in a PR; merging it tags vX.Y.Z (uQ's app-tag-release.yml) and runs
release.yml, whose `aur` artifact holds the AUR files. The AUR push is manual.

File changes go through `App.jobs` (never `QFile` from QML or a one-off helper), so they can be
undone. A job never overwrites: a clash asks (`Jobs::conflict` → `ConflictPopup`), Replace
trashes the old item first, copies are written as `.name.uqpart` and renamed when whole. Undo
never deletes what a job did not make and never moves over something (journal.cpp).
`UQPORTAL_SLOW_COPY_MS` (a pause per 1 MiB block) is for the smoke run only.

## More detail (read on demand, under `docs/agents/`)

- `qml-ui.md`: drop-downs, side list menus and width, drag-select band, thumbnails, right-click menus, Quick look, renaming several, split view, drags out of the list, `recent:` and `trash:`. Read before changing `qml/`.
- `integrations.md`: network folders (gvfs), oysterAV, uQexec, menu providers (GutCheck's Git menu).
- `admin-and-archives.md`: the pkexec administrator helper and its limits; browsing, unpacking and packing archives.
- `drives.md`: the drive menu (rename, format, repair) and the udisksd test rigs.
