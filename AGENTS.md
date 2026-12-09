# Agent notes for uQportal

The name people read is “uQportal” (README, help text, Settings, problem texts); the command,
package, repo, paths and ids stay lowercase `uqportal`.

| Path | What |
|---|---|
| `src/core/` | `uqportal_core`: no window. `request` (options vardict → Request, results vardict, the D-Bus struct types), `access` (an Access question and its results), `email` (ComposeEmail → the mail app's command), `account` (who the user is, for Account), `launcher` (DynamicLauncher: the icon, the results, which apps get an install token), `printsettings` (Print: what the print window chose as GtkPrintSettings, GtkPageSetup and CUPS options; the tokens), `cupsprint` (libcups: the printers, sending a job, Print to file), `portalconf` (portals.conf text), `config` (settings, last folder per app), `apps` (desktop entries), `places` (side list, typed paths, New folder), `foldermodel` (the list), `folderloader` (reads a folder on a thread pool, in batches), `mounts` (network/autofs paths from mountinfo, `probe` with a time limit), `transfer` (copy/move into a folder: part names, clash hook, Steps), `journal` (undo of Steps, trash and restore), `jobs` (the queue QML uses as `App.jobs`: progress, conflict, Cancel, Undo), `drivelist` (which UDisks2 block devices are drives, their names and error sentences; plain data) and `drives` (`App.drives`: the UDisks2 calls, all asynchronous), `trash` (the trashes as one place, home and other local drives: dirs, list, originals, erase, empty), `props` (Properties: facts and a cancellable size count), `desktopfile` (desktop-entry groups, localised keys, lists), `execline` (Exec lines: KDE-style quoting, field codes, starting), `terminal` (which terminal: `$TERMINAL`, `xdg-terminals.list`, a built-in list; its command and folder flags), `mimeapps` (mimeapps.list: the apps for a type, the default, setting it), `servicemenus` (KDE service menus that apply to a selection), `opener` (`App.opener`: open, Open with, set default, run an action), `cli`, `launch` (what a command line asks for: file manager, service or subcommand). Tests in `tests/core` use only this |
| `src/ui/service` | the backend on the bus: a QDBusVirtualObject at /org/freedesktop/portal/desktop (FileChooser, AppChooser, Request.Close, Properties); each later interface in its own `service_<name>.cpp` (Access, Email, Account, DynamicLauncher, Print; `propertiesOf` has their properties), opening its window through `Service::ask`. A new interface also goes into `data/uq.portal`, `conf::interfaces` (never `conf::core`), the README's list and `tests/gui/portals.sh` |
| `src/ui/dialogs` | one QML engine; a window per request with a `Ctl` it answers through; the `App` singleton |
| `src/ui/manager` | the file manager window: one per process, the bus name `io.github.asafelobotomy.uqportal.files` (a second run forwards its paths), and org.freedesktop.FileManager1; D-Bus starts `uqportal --daemon` for that name, which waits without a window until a call asks for one (`tests/gui/files-activation.sh`) |
| `qml/` | the windows: `FileDialog` (picker) and `Manager` (file manager, app id `…uqportal.files` so uQ's float rule for the picker doesn't catch it) share `Pane` (one folder: navigation, selection, the list), `TopBar`, `Sidebar`, `Preview`, `FileActions`, `JobBar`. A shared part asks its window only through `host`/`dialog` (`manager`, `openLabel`, `rowClicked`, `rowActivated`, `dropped`, `typeAhead`, `problem`). Inside a tab's delegate an id named like an Item property (`top`) resolves to the property: go through `win`; pure helpers in `qml/logic.js` (Node-tested in `tests/logic`) |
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

Every drop-down is a `UqCombo` (never a bare ComboBox). `FileActions` has two right-click menus: `menu` for picked items and `folderMenu` for empty space (nothing picked); entries that don't apply are hidden (`visible` + `height` + `enabled`), and the picker leaves out Cut, Move to trash and Open with. Open with and Actions are `AppsMenu` submenus inside `FileActions`' menus, filled in `fillOpens()` just before it pops up; `UqMenu`'s delegate hides a submenu's entry while the submenu is empty (don't add and remove submenus at run time: Qt leaves their entries disabled).

Network (`core/network`, GIO): gvfs mounts the address and its FUSE folder is then a plain path for the rest of the core; never parse that path, ask `App.network.placeFor(path)` for the name and top. Include `<gio/gio.h>` before any Qt header and stop the emission in the `ask-*` handlers (GIO's default handler otherwise answers "unhandled" at once). The window that started a connection asks its questions (`Sidebar.connecting`). Slow folders are not watched, so `Pane.rereadIfUnwatched` reloads after a job. `tests/gui/network.sh` is a root rig (sshd, /dev/fuse), not in CI; ssh never asks about localhost, so it uses the machine's own address.
Quick look (`QuickLook.qml`, one per `Pane`): Space in the list. The view gives its current row the keyboard, and a row is a button that would take Space as a click, so the row's own `Keys.onSpacePressed` starts it. A popup inside a component must not name a property after the id it is bound to (`pane: pane` binds to itself).
Administrator (`core/admin`, `src/admin_main.cpp`): the window never runs as root. In a local folder the person can't write to, `FileActions.asAdmin` sends New folder/file, Rename, Paste and Delete to `App.admin.run(verb, args, folder)`, which starts `pkexec /usr/lib/uqportal/uqportal-admin verb args…` (polkit action `io.github.asafelobotomy.uqportal.admin`, tied to that path); the helper does one `admin::perform` and exits. No undo, no trash, no replace (a taken name keeps both), and nothing in `admin::staysPut` ("/", the folders right under it, the first three folder levels of /usr, /etc, /boot, /efi, /var, /opt, /srv, /root, and home folders) is deleted, renamed or moved away; test it through `staysPut`, never by deleting real system folders (CI runs as root). gvfs's admin:// was tried and doesn't fit: it is mounted per client and has no FUSE folder. Keep the helper's verbs few and its checks strict; anything new it does needs a test in `tst_admin`. `tests/gui/admin.sh` is a root rig (test user, real pkexec and polkitd, a rule in place of the password window), not in CI. `UQPORTAL_ADMIN_VIA=""` runs the helper without pkexec (tests).

oysterAV (`core/scan`, `App.scan`): `Pane.askScanner` asks `oyst-cli status folder PATH --json` when a folder opens (never for slow folders, at most every 30 s per folder); rows read `App.scan.threat(path)` and the status bar `flaggedIn`/`summary`, all bound through `App.scan.revision`. `UQPORTAL_OYST` names another program (tests; "" means not installed). uQportal never starts a scan itself.

Archives (`core/archive`): bsdtar does the work as a child process, queued in `Jobs` like a copy (`Plan::Extract`/`Pack`). Unpacking goes into a hidden `.name.uqpart` folder first and the result is then given a free name; never pass `-P`. A menu entry hidden with `visible: false` must be `enabled: visible && …` too, or the arrow keys stop on it.

Renaming several: `RenamePopup` shows `Logic.renamePlan` live; `Jobs::renameMany` checks every name again before anything moves and is one undo entry. A row's TapHandler reads Ctrl/Shift on press (`mods`): the point `tapped` hands over has none.

Split view: `Manager.split` shows `splitPane` beside the tabs' stack; `win.pane` is the side worked on (`onRight`), `win.other` the opposite one. A pane says `focused()` when its list takes the keyboard, and `win.side()` switches.

A drag out of the list runs from `dragSource` in `FileList` through `Qt.callLater`, never from the row's own handler: `startDrag` is a nested event loop, and a folder reload during it destroys the row (Qt then aborts). `tests/gui/files.sh` step 11 crashed on this before the fix.

`recent:` and `trash:` are lists, not folders (`Pane.listed`): the loader fills them, nothing is pasted or made in them. Deleting from the trash is the only thing that can't be undone, so it goes through `ConfirmPopup` (Cancel holds the keyboard) and `trash::erase` refuses any path that isn't directly under a trash's `files/`.

File changes go through `App.jobs` (never `QFile` from QML or a one-off helper), so they can be
undone. A job never overwrites: a clash asks (`Jobs::conflict` → `ConflictPopup`), Replace
trashes the old item first, copies are written as `.name.uqpart` and renamed when whole. Undo
never deletes what a job did not make and never moves over something (journal.cpp).
`UQPORTAL_SLOW_COPY_MS` (a pause per 1 MiB block) is for the smoke run only.

Drive menu (`DriveMenu`, `FormatPopup`, `src/core/drivetools.cpp`): Rename (SetLabel), Format (Block.Format with tear-down) and Check and repair (Filesystem.Repair) on a drive's right-click in the file manager (`Sidebar.manageDrives`). After an unmount the list is stale for a moment, so they reopen with `mountNow`, and say their note once it is open (opening a folder hides what was said before). `sh tests/gui/drivetools.sh build shots` is its root rig (real udisksd, a loop stick renamed and formatted as NTFS, then checked), not in CI; a kernel without NTFS opens the result through ntfs-3g.

Drives: `sh tests/gui/drives.sh build shots` runs the side list against a real udisksd with
loop devices. It needs root in a privileged container (udevd must run before udisksd starts, or
udisksd sees no devices) and is not in CI; the encrypted-drive half needs dm_crypt in the kernel.
