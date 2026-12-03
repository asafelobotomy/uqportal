# Agent notes for uqportal

| Path | What |
|---|---|
| `src/core/` | `uqportal_core`: no window. `request` (options vardict → Request, results vardict, the D-Bus struct types), `portalconf` (portals.conf text), `config` (settings, last folder per app), `apps` (desktop entries), `places` (side list, typed paths, New folder), `foldermodel` (the list), `folderloader` (reads a folder on a thread pool, in batches), `mounts` (network/autofs paths from mountinfo, `probe` with a time limit), `cli`. Tests in `tests/core` use only this |
| `src/ui/service` | the backend on the bus: a QDBusVirtualObject at /org/freedesktop/portal/desktop (FileChooser, AppChooser, Request.Close, Properties) |
| `src/ui/dialogs` | one QML engine; a window per request with a `Ctl` it answers through; the `App` singleton |
| `qml/` | the windows; pure helpers in `qml/logic.js` (Node-tested in `tests/logic`) |
| `uq/pages/uqportal` | the uQ Settings page (uq_api 2); every command is a `uqportal` subcommand |
| `data/` | `uq.portal`, the D-Bus activation file, the systemd user unit, the hidden desktop file |

Rules: every reply to the portal waits for the window (`setDelayedReply`), and every request ends
exactly once (`Ctl::finish`). Read a vardict with `vardict()`, never `qdbus_cast<QVariantMap>`
directly on arguments you keep. Theme icons load synchronously (`image://icon`). The service sets
QT_NO_XDG_DESKTOP_PORTAL so Qt never asks the portal frontend about the backend itself. Never stat a path on the window's thread without `mounts::probe` (a dead network mount hangs a
stat for minutes). Keep files
under 400 lines of code (`scripts/check-loc.sh`).

Verify: `cmake --build build && ctest --test-dir build && node --test 'tests/**/*.test.mjs' &&
QT_QPA_PLATFORM=offscreen qmltestrunner -import tests/uq/stub -input tests/uq/tst_page.qml &&
sh tests/gui/smoke.sh build shots` (`ONLY_PORTAL=1` runs only the xdg-desktop-portal check,
`SMOKE_TRACE=1` traces it; `SMOKE_DEAD_MOUNT=/mnt/nas SMOKE_DEAD_PID=<sshfs pid>` adds the
dead-network-mount check: mount a local sshfs, the script freezes it with SIGSTOP).

Release: bump `VERSION` in a PR; merging it tags vX.Y.Z (uQ's app-tag-release.yml) and runs
release.yml, whose `aur` artifact holds the AUR files. The AUR push is manual.
