# The file manager's QML: menus, side list, selection, Quick look, split view, drags, lists

Moved from AGENTS.md. Read before changing anything under `qml/`.

Every drop-down is a `UqCombo` (never a bare ComboBox). The side list's right-click menus are `DriveMenu` (drives, file manager) and `PlaceMenu` (bookmarks: `App.ops.renameBookmark/moveBookmark/unbookmark`); `SideHandle` sizes the side list and keeps its width in `~/.config/uqportal/window.conf` (QtCore Settings, not the config file, whose keys are choices). `Band` (under the GridView, so only presses no row takes reach it) draws the drag-select band; its rows come from `Logic.rowsInBand`. tests/gui/parity.sh drives these with the mouse. Thumbnails: `thumbs::leavesNoTrace` (trash, /run/media or /media, device-mapper sources on another mount than the cache) keeps them out of the cache; thumbnailers run through `thumbs::sandboxed` (bubblewrap, probed once, plain run when it can't work; glycin's own thumbnailers work nested). `FileActions` has two right-click menus: `menu` for picked items and `folderMenu` for empty space (nothing picked); entries that don't apply are hidden (`visible` + `height` + `enabled`), and the picker leaves out Cut, Move to trash and Open with. Open with and Actions are `AppsMenu` submenus inside `FileActions`' menus, filled in `fillOpens()` just before it pops up; `UqMenu`'s delegate hides a submenu's entry while the submenu is empty (don't add and remove submenus at run time: Qt leaves their entries disabled).

Quick look (`QuickLook.qml`, one per `Pane`): Space in the list. The view gives its current row the keyboard, and a row is a button that would take Space as a click, so the row's own `Keys.onSpacePressed` starts it. A popup inside a component must not name a property after the id it is bound to (`pane: pane` binds to itself).

Renaming several: `RenamePopup` shows `Logic.renamePlan` live; `Jobs::renameMany` checks every name again before anything moves and is one undo entry. A row's TapHandler reads Ctrl/Shift on press (`mods`): the point `tapped` hands over has none.

Split view: `Manager.split` shows `splitPane` beside the tabs' stack; `win.pane` is the side worked on (`onRight`), `win.other` the opposite one. A pane says `focused()` when its list takes the keyboard, and `win.side()` switches.

A drag out of the list runs from `dragSource` in `FileList` through `Qt.callLater`, never from the row's own handler: `startDrag` is a nested event loop, and a folder reload during it destroys the row (Qt then aborts). `tests/gui/files.sh` step 11 crashed on this before the fix.

`recent:` and `trash:` are lists, not folders (`Pane.listed`): the loader fills them, nothing is pasted or made in them. Deleting from the trash is the only thing that can't be undone, so it goes through `ConfirmPopup` (Cancel holds the keyboard) and `trash::erase` refuses any path that isn't directly under a trash's `files/`.
