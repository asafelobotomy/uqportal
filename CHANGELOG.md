# Changelog

## [0.39.0] - 2026-12-26

Three gaps from the review of 25 December, all in copying and moving.

- **A copy keeps more than the bytes.** A copied folder keeps its changed date (it used to get today's), and files, folders and links keep their extended attributes: comments, tags, and the note browsers leave about where a download came from. A drive that can't hold attributes (FAT, exFAT) just goes without them.
- **A pipe can't hold up a copy.** A folder with a named pipe in it (some programs leave one behind) stopped the copy for ever at that entry, with no way but Cancel. Pipes and sockets are now made again at the other end and never opened. Only the administrator can copy a device file; for anyone else that copy stops with an error instead of reading the device without end.
- **A move to another drive waits for that drive.** The original was removed as soon as the copy was written, which on a USB stick can be a long while before the data is really on it: pull the stick then, and both were gone. The move now waits until the drive says it holds the copy. If the drive fails at that point, the original stays and the half-made copy is taken away.
- CI: `tst_keeping` checks the dates, the attributes, a pipe in a folder, and a move to another drive that fails at the last moment.

## [0.38.0] - 2026-12-26

- **A list of keyboard shortcuts.** F1, or Settings › Keyboard shortcuts, shows every key the file manager has, by group. Keys you set yourself for right-click menu entries are not in it.
- CI: `tests/gui/keys.test.mjs` checks that the list and the keys in the QML files agree.

## [0.37.0] - 2026-12-26

- **The view menu is short, and its choices are icons.** List, Grid and Folder columns are three icons in one row; two folders side by side and the folder tree are the next; zoom is the last. The menu stays open while you choose, so you see each one behind it. Under them are Sort by, Group by, New window and Reopen closed tab. With the keyboard, Down goes to a row, Left and Right along it, Return chooses.
- **Settings** (the gear in the bar, or Ctrl+,). What used to fill the view menu is there: hidden files, folders first, thumbnails, preview on hover, columns, folders open in place, searching subfolders and inside files, remembering each folder's view. So are the settings that were only in uQ Settings or the config file: one click, asking before the trash, last time's tabs, Git dots, Recent, where the picker starts, and the right-click menu's entries. A setting that isn't at its default is marked, with a button that puts it back.
- **Empty trash…** is in the right-click menu of Trash in the side list. It asks first, and is greyed out when the trash is empty.
- **Folders say how much space they use**: in the Size column, under the name in the grid, in the preview on hover and in the bottom line. It counts ten folders deep; "4.2 GB+" means there is more further down. Settings › Folder sizes counts 1, 3 or 5 levels, everything, or turns it off (`folder_sizes`). Sorting by size now sorts folders too. The counting runs on idle threads, only for folders on show, stops when you go elsewhere, and leaves out network drives, other drives and snapshots inside a folder. Until a size is in, the folder shows its number of items as before.
- **A right click keeps what is picked.** In a folder that was scrolled down, a right click acted on another place in the list: it dropped the selection, or picked a different file for the menu. It now goes by where the pointer is.
- CI: `tests/gui/settings.sh` does all of this with a real pointer and keyboard; `tst_foldersizes` checks how deep a count goes and what it leaves out.

## [0.36.0] - 2026-12-26

Two fixes from the review of 25 December: one that could break links, one that froze the window.

- **A link inside a copied or moved folder stays as it was written.** A relative link, such as `current -> v2`, was copied as a link to the original folder's `v2`. After a move to another drive the original was gone, so the link pointed nowhere. It is now copied as written and points inside the copy. Git checkouts, Wine prefixes and `node_modules` folders are where this showed.
- **Empty trash, Delete in the trash and Shift+Delete run as jobs.** They ran in the window itself, which stood still until a big folder was gone. They now show in the bottom bar like a copy, name what is being deleted and can be stopped. What was deleted before Stop stays deleted, and the bar says so. A thing that couldn't be deleted is named when the job ends.
- Tests: `tst_transfer` checks the link as written and where it leads; `tst_jobs` stops a delete of 3,000 files part way; `tst_trash` waits for the jobs.

## [0.35.0] - 2026-12-23

Devices and network: the last set of gaps from the check against other file managers.

- **Disc images open as drives.** "Open as a drive" in the menu of an .iso or .img file hands it to the disk service: it joins the side list like a drive that was plugged in, read-only, and its eject button takes it away again. Nothing is unpacked or copied.
- **A Network window.** "Connect to…" in the side list is now "Network": the address field as before, and under it the computers and shares the network itself announces (where gvfs finds any) and the folders you connected to before, newest first. Enter or a click connects; Delete, or the ✕, forgets one. A password in an address is never kept. The help line names ftp, dav/davs (WebDAV, Nextcloud) and nfs beside sftp and smb; they worked when typed, but nothing said so.
- **Send to.** A file's right-click menu has Send to: "Email…" opens a new message in your mail app with the files attached, and each of your own devices that is on Tailscale is listed to send the files to by Taildrop. The bottom line says when they have arrived, or why not.
- **Open with › Other app…** lists every installed app that takes files, to search and pick from, with "Always open this kind of file with it". Open with now shows for files no app is set for, too. With bindaru installed, **Find an app…** there opens it with a search for that kind of file.
- "Send to" can be left out like the other entries (Choose menu entries…).
- CI: `tests/gui/reaching.sh` does the Network window, Send to, Other app and Find an app with a real pointer and keyboard (stand-ins for Tailscale and bindaru); `tests/gui/images.sh` opens and ejects an image against the real disk service (privileged rig, like drives.sh); `tst_reaching` checks remembered folders, the device list, the send and the app list.

## [0.34.0] - 2026-12-23

Look and know: the third set of gaps from the check against other file managers.

- **Folders in a colour or with a symbol.** Properties on a folder has a Look row: fifteen colours and ten symbols (documents, pictures, music, videos, downloads, games and more) from the icon theme. The choice is kept in the folder's own `.directory` file, which Dolphin reads too, so a folder coloured there shows here and the other way round.
- **What a picture, film, song or PDF says about itself**, in Properties: a photo's size, when it was taken and with which camera; a film's or a song's length, picture size, title, artist and album and how it is stored; a PDF's pages, title and author. Films and songs need `ffprobe` (part of ffmpeg), PDFs `pdfinfo` (poppler); both run in the same sandbox as thumbnailers.
- **Quick look plays films and songs.** Space on one plays it where its thumbnail was, with a line that shows how far it is. P pauses and goes on, Shift+Left and Shift+Right step ten seconds, a click on the line goes there. (New dependency: `qt6-multimedia`.)
- **Quick look turns a PDF's pages**: PgDn and PgUp, with "Page 2 of 12" below. Needs `pdftoppm` (poppler); without it the first page's thumbnail shows as before.
- **Run and Run in terminal** in the right-click menu of a script or program that has its run bit set. Run starts it in its folder; Run in terminal keeps the terminal open until Enter, so what it printed can be read.
- **Choose which right-click entries show.** "Choose menu entries…" in a folder's menu lists the entries that can be left out (Copy path, Copy to and Move to, Duplicate, links, Invert selection, bookmarks, Star, Earlier versions, the terminal, Run, Select matching, Filter names). Their keys go on working. Kept as `menu_hide` in the config.
- CI: `tests/gui/looking.sh` does all of this with a real pointer and keyboard; `tst_looking` checks the facts read from files, a folder's look, what Run applies to and the setting.

## [0.33.0] - 2026-12-23

Finding and naming: the second set of gaps from the check against other file managers.

- **Narrow a search by kind, date and size.** The funnel beside the search box (or Ctrl+Shift+F) opens a row with three choices: Folders, Documents, Pictures, Music, Videos or Archives; changed today, this week, this month or this year; and four sizes. They narrow what you typed, and with nothing typed they list everything of that sort in the folder and the folders below it. Closing the row takes the narrowing off.
- **Saved searches.** "Saved searches" in that row keeps the search (its folder, words and narrowing) under a name of its own, such as "report in Documents, pictures, this week", and runs any saved one again. Forget removes one.
- **Starred.** Star in the right-click menu marks a file or folder with a ★ and keeps it in a Starred place in the side list, which shows once something has a star. Remove star takes it off. A star goes with the path: a starred file that is renamed or moved loses it.
- **More ways to rename several files** (F2 with more than one picked): Change case (lower, UPPER, Each Word, First letter), Add text before or after the name, and Add date, which puts the day each file was last changed before or after its name. The ending (.jpg) stays as it is, and as before the list shows every new name first.
- **Sort by ending** (.jpg before .pdf) and **by when a thing was made** (View menu; a click on the Created column sorts by it too).
- **Folders open in place in the list.** Each folder has a small arrow: a click on it, or Right on the keyboard, shows what it holds under it, a step in; Left closes it or goes to the folder a row is in. What is shown there is picked, opened, renamed and dragged like any row, and follows changes on disk. View › "Folders open in place in the list" turns the arrows off.
- CI: `tests/gui/finding.sh` does all of this with a real pointer and keyboard; `tst_finding` checks the narrowing, the sorts, opened folders, stars and saved searches.

## [0.32.0] - 2026-12-23

Everyday file work: ten things other file managers do that uQportal didn't, from a check against GNOME Files, Nemo, Thunar, COSMIC Files, Finder and Explorer.

- **Links are marked.** A link carries a small arrow on its icon, says "Link to …" in the Type column, and the card on hover says where it points. A link that leads nowhere has a red mark and reads "Broken link".
- **Redo** (Ctrl+Shift+Z or Ctrl+Y, and in the right-click menu): what Ctrl+Z took back is done again, be it a copy, a move, a rename, a new file or folder, or a move to the trash. Doing something new clears it, as everywhere.
- **What you paste is picked.** In the file manager, files just pasted, duplicated, linked or unpacked are selected and brought into view, so in a full folder you see where they went.
- **A copy says how fast it goes and how long it still needs** ("2.5 MB/s · about 2 minutes left"), and has **Pause** beside Stop.
- **Folders merge.** A folder pasted or dropped where a folder of its name is already offers Merge: what is coming goes into the one there, a file that is in both is asked about on its own, and "do the same for the others" for files never replaces a folder. A moved folder that ends up empty goes to the trash, so Ctrl+Z puts everything back.
- **You choose what a drag does.** Ctrl copies, Shift moves and Ctrl+Shift links, where the desktop passes the keys on. A drag with the right mouse button asks when you let go: Move here, Copy here, Link here or Cancel.
- **A drag opens folders on its way.** Rest it on a folder for a moment and the folder opens; rest it on a tab or a place in the side list and that shows, so a file can be carried down into a folder inside.
- **Paste a copied picture or text as a file**: with no files on the clipboard, Ctrl+V makes "Pasted picture.png" or "Pasted text.txt" (Ctrl+Z takes it back).
- **Folders say how many things they hold** in the Size column ("12 items"). Not on network drives, where each look costs a round trip.
- **Back and Forward have a list**: a right click or a long press shows the places before (or after), and one click goes several steps. **The arrows in the path bar** list the folders beside each step.
- CI: `tests/gui/everyday.sh` does all of this with a real pointer and keyboard; `tst_everyday` checks Redo, merging, pausing and the link facts.

## [0.31.2] - 2026-12-22

- **Text from outside, such as a file name, is shown as plain text.** Before, text written like a web page could make the app load a picture from the internet.

## [0.31.1] - 2026-12-22

- **Scroll bars are thin and stay where you can see them.** Every list shows a thin scroll bar while there is more than fits, in uQ's colours and with room of its own, so it never covers a row. Settings › Look and layouts › Windows in uQ sets how wide it is and whether it hides until you scroll (uQ 0.3.112 or newer).

## [0.31.0] - 2026-12-22

- **Earlier versions of a file or folder** (right click › Earlier versions, Ctrl+E, or a page of its own in Properties). When the drive keeps snapshots (snapper on Btrfs, or ZFS), it lists what the file was before, once per version that is different, with when it was changed and the snapshot it is in. **Open** looks at one, **Copy out** puts it beside today's with the date in its name, and **Put back** swaps it in: today's goes to the trash, and Ctrl+Z brings it back.
- **Look inside a folder as it was**: a folder's earlier version opens like any folder, read only, and "Put back where it was" there brings back a file that was deleted since.
- Snapshots only the administrator may see: "Let me look in them…" asks for the password once and gives you, and only you, the right to look (snapper's own way, an access list entry on its folder). What is in a snapshot keeps the rights it had.
- CI: `tests/gui/versions.sh` puts versions back, copies one out and looks inside a folder with a real pointer and keyboard.

## [0.30.1] - 2026-12-22

- **Changed settings stand out.** On the app's page in uQ Settings, a setting that isn't at its default is tinted, and a button beside it says what the default is and puts it back.
- Every problem this app can report has a way out in uQ's Settings › Problems: a button that fixes it, a page to open or a command to copy. A crash record can be read only by you.
- Logging out no longer counts as uQportal failing. Its background service used to stop with an error when the screen went away, and was started again for nothing.

## [0.30.0] - 2026-12-21

- **Folder columns** (View › Folder columns, Ctrl+3), Dolphin's and Finder's column view: the folders above the one on show stand side by side to the list's left, from your home folder (or `/` outside it) down, each with the way you came picked. A click on a folder in a column goes there; a click on a file goes to its folder with the file picked. The columns take up to two thirds of the pane and scroll in from the left in deep folders; only the columns that change are read again. Ctrl+1 and Ctrl+2 go back to the list and the grid. Also in uQ Settings › uQportal › View.
- A review of the file picker, copies, archives and a long session found nothing to fix: a picker window opens in about 130 ms after the first, with no memory or thread growth over 40 requests; copying 20,000 small files or a 1 GB file takes within a quarter of `cp`'s time; closing tabs gives memory back to the same level each time.
- CI: `tests/gui/columns.sh` clicks through the columns with a real pointer.

## [0.29.0] - 2026-12-21

- **Recent locations** in the side list's Recent section, as Dolphin has: the last 50 folders opened in the file manager or the file picker, newest first, each with the folder it is in and when it was opened. A right click on empty space there offers "Forget recent locations". Kept in `~/.local/state/uqportal/recent-folders`; nothing is kept when recent things are turned off (`show_recent = false`).
- CI: `tests/gui/side.sh` opens Recent locations and forgets them.

## [0.28.0] - 2026-12-21

Faster and steadier with big and busy folders, and games show their covers.

- Fixed: **the list jumped back to the top** whenever a file came or went in the folder on show (a download finishing, a file saved by another app). The list now changes in place: it stays where it was, keeps the picked files and the keyboard's file, and only a new list (another folder, a search, a new sort) starts at the top. Widening the window keeps the place too.
- **Search and the filter bar are about ten times faster** in big folders: the folder is put in order once, and each key only picks from it (about 20 ms a key in a folder of 50,000 files, was about 190 ms). Sorting and grouping take half the time.
- **A folder that keeps changing updates while it does** (a copy into it, a build): it is read again at least every second or so, rather than only once the changes stop, and a read already on its way is let finish instead of starting over. A read that finds the same entries changes nothing on screen.
- **Thumbnails of files scrolled past are dropped** before they are made, so the ones on screen come first (a fast scroll through a folder of videos used to queue every thumbnailer on the way).
- **Copies use the kernel's own copy** where it can: within one Btrfs or XFS drive a copy is instant and takes no space until either file changes; elsewhere the bytes no longer pass through uQportal. Other drives and network folders copy as before.
- Keeping the selection across a reload no longer looks through the whole list for each picked file (Select all in a big folder could stall the window for seconds when a file changed).
- The Trash's full or empty icon no longer looks at the system's own filesystems (proc, cgroups, container layers, automount points) after each job.
- **Games show their cover on the cartridge**: a ROM in the grid, the list, the hover card and quick look is drawn as its cartridge, card or disc (uQ's drawings), with its cover on the sticker when there is one: a picture of the same name beside it or in a `covers`, `boxart`, `images` or `media` folder, a `cover`/`folder` picture in the game's own folder, or romforge's (its Media folder, and inside its `.zip` files). A new or deleted cover shows at once, in those folders too.
- **Files many systems share get the right one**: a `.zip`, `.iso`, `.chd`, `.cue` or `.bin` in a folder named after a system (`SNES`, `psx`, `Sega - Saturn`…) shows as that system's cartridge or disc, and an `.iso` or `.rvz` anywhere is recognised from its own header (PlayStation, PS2, PSP, GameCube, Wii, Saturn, Dreamcast, Sega CD, 3DO).
- DS games and PSP packages without a cover show their own icon on the card.
- Fixed: a wrong password for a ZipCrypto-locked `.zip` got past its check about one time in 256 and then said the archive was damaged; it now asks for the password again.
- Fixed: a file whose thumbnail couldn't be made showed an empty space instead of its icon.
- CI: `tests/gui/roms.sh` adds and deletes covers while the folder is open; `tests/gui/live.sh` adds files to a folder scrolled to its end and checks the list stays put.

## [0.27.0] - 2026-12-18

- **The side list in Dolphin's sections**: Places (Home, your folders, bookmarks, Trash), Remote (network folders, Connect to…), Recent (Recent, Changed today, Changed yesterday), Devices (this computer's drives) and Removable devices (USB sticks, phones' cards), each under its heading.
- **Each drive shows its storage**: a fill bar and "56 GB free of 252 GB" under its name in the side list (red when nine tenths full), and the same text with a bar at the right of the status line for the folder's drive.
- **Thumbnails by default**: the usual view is now the grid of thumbnails, as Dolphin opens. Anyone who chose the list keeps it (`view = list`, or View › List).

## [0.26.0] - 2026-12-17

- **Drives show how full they are**: a thin bar under each mounted drive in the side list (red when nine tenths full), with "free of" on hover.
- **Hide places**: right-click any place or drive, "Hide from the side list"; "Show hidden places (n)" on the same menu lists them again, dimmed, so one can be put back. Kept in `~/.config/uqportal/hidden-places`, shared by the file manager and the file picker.
- **Changed today** and **Changed yesterday** in the side list, as Dolphin's "Modified today/yesterday": the files below your home folder whose contents changed that day, newest first, each with its folder. Found by a walk (no index; hidden folders and network folders are left out, at most 500 files). Left out of the picker too when `show_recent` is off.
- **Folder tree** (F7, or View › Folder tree in the side list): the side list shows every folder from / down, opened up to the folder on show. A click goes there, the arrow (or Right and Left) opens and closes, the Menu key offers a new tab. Kept for the next window.
- **Properties** has pages (Alt+1, Alt+2, Alt+3):
  - General adds **Opens with**: the app that opens this kind of file, and choosing another makes it the default everywhere.
  - **Access**: who may read and change it (you, its group, everyone else) and Can run as a program; only what is yours can be changed.
  - **Checksums**: MD5, SHA-1, SHA-256 and SHA-512 of a file, worked out when the page opens, each with a copy button. Paste a checksum from a download page to see whether one matches.
- Fixed: a bookmark's right-click menu left empty space where the bookmark-only entries are hidden.
- CI: `tests/gui/side.sh` opens Changed today, hides a place, follows and clicks the folder tree, changes access and compares a checksum.

## [0.25.0] - 2026-12-17

- **Copy to… and Move to…** on the file menu: type the folder (it starts at this one), and the picked things go there as a job you can stop and undo.
- **Duplicate** puts a copy beside each picked thing ("notes (copy).txt"); **Make a link** puts a link beside it ("Link to notes.txt"); **Paste as link** on the folder's menu links to the copied files here. Ctrl+Z takes each back.
- **Filter bar** (Ctrl+I, or "Filter names…" on the folder's menu): narrows this folder's list as you type, by part of the name or a pattern such as `*.jpg`; Esc or ✕ closes it. The search box takes `*` and `?` patterns too.
- **Invert selection** (Ctrl+Shift+A) and **Select matching…** (a pattern such as `IMG_2024*`).
- **Keys for apps' right-click entries**, as Dolphin's service menu shortcuts: "Shortcuts for actions…" on the folder's menu lists every entry; type keys such as Ctrl+Alt+K or F9. The keys run the entry on what is picked (or the folder) and show beside it in Actions. Kept in `~/.config/uqportal/action-keys`.
- CI: `tests/gui/actions.sh` filters, inverts, duplicates, links and runs an entry by its key.

## [0.24.0] - 2026-12-17

- **Last time's tabs.** Opening uQportal without a folder shows the tabs (and the right side of a split view) it had when it last closed, as Dolphin does. Folders that are gone are skipped. The `restore_tabs` setting (on by default, also on the uQ Settings page) turns it off; the tabs are kept in `~/.local/state/uqportal/session`.
- **Reopen closed tab** with Ctrl+Shift+T (the last ten), also in View and in a tab's menu.
- **A tab's menu.** Right-click a tab (or Menu / Shift+F10 on it): New tab, Duplicate tab, Reopen closed tab, Move to a new window, Close other tabs, Close tab.
- **More than one window.** Ctrl+N (View › New window) opens another window on the same folder; "Move to a new window" takes a tab out into one. Show in folder from other apps goes to the window used last.
- CI: `tests/gui/tabs.sh` closes and reopens tabs, uses the tab menu, opens windows and starts again on last time's tabs. The archive password test waits longer, as a busy CI runner can take over 5 s per try.

## [0.23.0] - 2026-12-17

- **Zoom.** Ctrl+wheel, Ctrl++ and Ctrl+- make the list's rows and icons, or the grid's thumbnails, bigger or smaller in five steps; Ctrl+0 goes back to the usual size. The list and the grid keep their own sizes (`zoom_list`, `zoom_grid`), also in View › Zoom in / Zoom out.
- **Groups.** View › Group by puts files under headings, as Dolphin's "Show in groups" does: by date (Today, Yesterday, Earlier this week, Last week, Earlier this month, then each month and year), by type (Folders, Pictures, Videos, Music and sound, Documents, Text and code, Archives and disk images, Programs and packages, Fonts), by size (Huge, Large, Medium, Small, Tiny, Empty) or by first letter. Each group starts on a line of its own in the grid too. The `group` setting, also on the uQ Settings page.
- **Columns.** Besides Type, Size and Modified, the list can show Created, Owner and Permissions (rwxr-xr-x). Right-click a column heading, or View › Columns, to choose; drag a heading's left edge to widen it, and double-click there for its usual width. Columns that don't fit drop off from the right so the name keeps room. The `columns` setting; widths are kept in `window.conf`.
- **Each folder keeps its view** when View › "Remember the view of each folder" is on (`per_folder_view`): list or grid, sort, groups and zoom chosen in a folder stay with it, kept in `~/.local/state/uqportal/views`, never in the folder. "Use the usual view here" forgets one folder's.
- Shift+arrows, Shift+Page Up/Down and Shift+Home/End pick from the anchor as Dolphin does; Ctrl+arrows move without picking and Ctrl+Space picks or unpicks the current file.
- CI: `tests/gui/view.sh` zooms with real keys and the wheel, groups, adds columns and keeps a grid for one folder.

## [0.22.0] - 2026-12-17

- **Preview on hover, like Dolphin's tooltips, but small.** The preview panel beside the list is gone; instead, rest the pointer on a file or folder for a moment and a small card (about 224 px wide) appears beside the pointer: a picture, video or PDF's thumbnail, or the first lines of a text file, with the name, type and size, a picture's size in pixels ("1600 × 1000 pixels"), how many things a folder holds, and when it changed. It goes as soon as the pointer moves to another row, leaves the list, clicks, or the list scrolls, and doesn't come back on a row you just clicked. Network folders get no count or pixel size, so a drive that has gone away never holds the window. It works the same in the file picker. View › "Preview on hover" (the `preview` setting, also on the uQ Settings page) turns it off; Space still opens Quick look for a large view.
- The list keeps its full width when a file is picked, in the file manager and the picker.
- CI: `tests/gui/hover.sh` rests a real pointer on a picture, a text file and a folder, and checks the rows still light up under the pointer.

## [0.21.0] - 2026-12-14

- **Every click has a keyboard path**, so a mouse alone, a keyboard alone and a controller alone (which uQ turns into arrows, Return, Escape and Tab) do the same things:
  - Tab reaches the list's column headings; Return or Space sorts by one, and again turns the sort round.
  - Tab reaches the line between the side list and the files: Left and Right make the side list narrower or wider, Home or Return puts it back.
  - Tab reaches **Dismiss** on a problem in the status line.
  - The file picker takes Alt+Right for Forward, as the file manager does.
  - Each shows uQ's focus ring.
- CI: uQ's uq-nav kit (`scripts/check-uq-nav.sh`) fails the build on a click target the keyboard can't reach.
- The preview panel no longer logs "Unable to assign [undefined]" when a new tab opens while a file is picked.

## [0.20.3] - 2026-12-13

- **On uQ, turning uQportal on no longer freezes uQ's portal routing.** `uqportal enable` (Settings › Apps › Files) wrote its own copy of uQ's `uq-portals.conf` into `~/.config/xdg-desktop-portal/`, which then hid every later uQ route (a copy made before uQ 0.3.96 has no screen-awake line, so apps couldn't keep the screen on). uQ (0.3.99 and later) routes all of uQportal's windows itself, so `enable` now writes nothing there and removes such a copy; `disable` writes one without uQportal's lines.
- Quick look with nothing to show no longer logs "Failed to get image" four times.

## [0.20.2] - 2026-12-11

- **Settings page looks like uQ's own.** An icon on every setting row in its uQ Settings page, and the page laid out like uQ's own.

## 0.20.1

- The drop-down is uQ's shared one (uq-qml 1.0.0); its list is now at least 150 px wide.

## 0.20.0

- **Git state dots on repo folders** (off by default: `git_dots`, or Settings › Files › "Show git state dots on repo folders"). With GutCheck 0.34.0 or later, each repo folder in the list gets a small dot: green nothing to do, yellow changes not committed, accent commits to push or pull, red a conflict (hover says which). They come from local git only, are asked once per folder you open and again after a Git menu step, and never for network folders. A menu provider adds them with a `Dots=` command.
- **Dolphin menus an app covers itself are left out**: a KDE service menu with `X-uQportal-Hide=true` doesn't show in uQportal's right-click menu. GutCheck's new Dolphin Git menu uses it, since uQportal has its own.

## 0.19.1

- **A menu provider's answer can carry a note and warnings.** After "Clone here…", GutCheck
  (0.33.0 or later) has oysterAV check the new clone when it is installed: a clean result is
  added to the "Done" line, and a threat is shown as a problem to look at in oysterAV first.

## 0.19.0

A Git submenu on the file manager's right-click menu, from GutCheck (0.32.0 or later), through a
new way for apps to add a submenu: menu providers (`/usr/share/uqportal/menus/*.menu`).

- **On a picked repo, or empty space in any folder**: the branch and what is waiting (to push,
  to pull, changed), Fetch, Pull, Push, Commit all…, switching and making branches, merging, the
  pull requests ready to merge, and Open in GutCheck. In a folder that isn't a repo: Clone here…
  and Fork and clone here….
- **Fetch, pull and push run straight away** and the bottom line says how it went. Everything
  else shows a preview first: the exact commands, the files a commit takes, how to undo it; a
  risky step asks you to type the repo's name. GutCheck checks again as it runs and does nothing
  if the repo changed since the preview.
- The submenu says "Checking…" until GutCheck answers (it runs off the window), keeps the answer
  for 20 seconds, and never asks about network folders.

## 0.18.0

Windows programs and Wine prefixes on the file manager's right-click menu, through uQexec
(uQ's Windows app support; 0.1.7 or later). The **uQexec** submenu shows only where it has
something to offer, and only when uQexec is installed.

- **A Windows installer or program** (.exe, .msi, .com): Install as an app… (uQexec's window,
  which asks before anything runs), Run once in a sandbox, and Run in each installed Windows app,
  for a patch, a mod or a second program that belongs in that app's C: drive.
- **A program or shortcut (.lnk) inside an app's C: drive**: Run in that app, Add to the app
  menu (the bottom line says what was added) and Open the app in uQexec.
- **An app's folder, its prefix or its C: drive**, or empty space anywhere inside it: Open in
  uQexec, Open its C: drive, and the app's Windows tools as uQexec's app page has them (Wine
  settings, Add or remove programs, Task manager, Registry, File explorer, Command prompt, Stop
  all its programs).
- **Other Wine prefixes** (~/.wine, or one a script made): Open its C: drive and the same tools,
  which run with Arch's Wine outside a sandbox, as that prefix ran before. Proton's prefixes
  (Steam's compatdata) and Bottles' bottles get only Open its C: drive: a Wine of another version
  would update them.

## 0.17.0

The file manager reads archives like folders, and keys catch up with other file managers.

- **Shift+Delete deletes for good**, after asking (Cancel has the keyboard), without the trash. It never deletes the home folder or a folder right under "/", and a link goes without what it points to. **Alt+Home** goes to the home folder, in the file manager and the picker.
- The README says what the file manager does today and how to make it the default for folders; it no longer says Dolphin shares the GTK bookmarks (Dolphin keeps its own). The AUR package suggests `papers` for PDF thumbnails, and its uQ line names the Files page.
- **See what is in an archive without unpacking it.** Enter on a zip, 7z, rar, tar (and its compressed kinds), cab or iso shows what it holds like a folder, when no other app opens archives or uQportal's archive entry (`io.github.asafelobotomy.uqportal.archives.desktop`, `uqportal --archive FILE`) is the default; "Show what's inside" on the right-click menu does it either way. Folders in it open, the path bar and Alt+Up go back out, and nothing in the archive can be changed. uQportal now links libarchive and reads archives itself.
- **Take things out of an archive.** Inside one, Enter on a file opens it (it is taken out to a folder of its own in /tmp first), and the right-click menu has "Extract next to the archive" and "Extract to…" for what is picked, or for the folder on show when nothing is. "Extract to…" is also on the menu of an archive in a folder; it asks where, and makes that folder when it isn't there. Unpacking now runs in uQportal itself (libarchive), not bsdtar: it still never writes outside the folder or through a link, and now keeps the executable bit and file dates.
- **Zip files with a password open.** Browsing into one, extracting or opening a file in it asks for the password (and again if it was wrong); it is given to libarchive in this process, never put on a command line, and kept only while uQportal runs. A 7z or rar with a password says to use 7-Zip or Ark, as libarchive can't decrypt those.

## 0.16.0

Privacy, from the 2026-12-09 audit.

- **Thumbnails don't outlive the trash or a drive.** Pictures and videos in the trash, on a plugged-in drive (USB stick, card) or on an unlocked encrypted drive still get thumbnails, but they are no longer saved in `~/.cache/thumbnails`, where they stayed after the trash was emptied, the stick pulled out or the drive locked again. They are made when shown and kept in memory only.
- **Thumbnailers run in a sandbox.** The programs that make thumbnails of videos, PDFs and fonts (ffmpegthumbnailer, poppler and the like) read whatever lands in a folder you open, so a crafted file could attack them. When bubblewrap is installed they now run without network, with the system read-only and the home folder hidden: they see only the one file and write only their picture. Without bubblewrap they run as before.
- **Recent can be hidden.** Recent lists the files apps used lately, and every app's file picker showed it, whichever app asked. A new switch, "Show Recent in the side list" (`show_recent`, on the uQ Settings page), takes it out of the file manager and every picker.

## 0.15.0

The side list, tabs and list catch up with other file managers (2026-12-09 audit).

- **Bookmarks can be changed in place.** Right-click a bookmark in the side list for Rename bookmark…, Move up, Move down and Remove bookmark. They change GTK's bookmarks file, so Dolphin, Nautilus and Thunar see the same. Any other place's right-click menu has Open and, in the file manager, Open in new tab.
- **A wider or narrower side list.** Drag the line beside it; the width is kept for the next window, picker included. Double-click the line for the usual width.
- **Pick files by drawing a band.** Drag from empty space in the list or grid: everything the band touches is picked, and Ctrl or Shift adds to what was picked. The list scrolls on near its top and bottom edges.
- **Sort either way, and by type.** A click on the sorted column's heading turns the sort round (Z to A, oldest first, smallest first), shown by its arrow. Type is now a column to sort by, and View has "Sort by type" and "The other way round"; the uQ Settings page has the switch too (`sort_reverse`). Recent and the Trash keep their own order, so their headings no longer pretend to sort.
- **Tabs show what they hold.** Home, the Trash, Recent, drives and network folders have their own icons. A + button opens a tab, Ctrl+Shift+PgUp and Ctrl+Shift+PgDown move the shown tab, and files dropped on a tab go into its folder.
- **The mouse's Back and Forward buttons** go back and forward in the file manager and the picker.
- **Can run as a program**, in Properties of a file of yours, sets or clears its permission to run (for whoever may read it).
- **Print to a file shows a plain path** (`~/Documents/report.pdf`) instead of a `file:///` address, says when it would replace a file, and says why when the folder can't be written.
- The Trash in the side list shows a full bin when anything is in it.
- Free space at the bottom follows copies, moves and deletes, and "5 min ago" style dates move on while the window is open.

## 0.14.0

The look, from the 2026-12-09 audit.

- **Dropdowns in uQ's look.** The picker's file types, the print window's printer, format, pages, paper and orientation, and the choices apps add to Access and the picker were Qt's plain drop-downs: grey, square, with a hard-to-read pressed state and a list that covered the labels. They are now quiet rounded fields with a chevron, like the buttons and text fields beside them, and their lists mark the choice as every uQ menu does: the one in effect solid, the one under the pointer or keys see-through (UqCombo). A list opens upward when the window ends below it.
- **Two right-click menus instead of one long one.** A file's menu held 22 entries, as tall as the window, with folder actions mixed in. Right-clicking a file or folder now shows what you can do with it: Open, Open with, Actions, Compress or Extract, Cut, Copy, Copy path, Rename, Move to trash and Properties, plus Open in new tab, Open terminal here and Add to bookmarks on a folder. Right-clicking empty space shows what you can do in the folder: New folder, New file, New from template, Paste, Undo, the folder's Actions, Open terminal here, Copy path, Add to bookmarks, Select all and Properties. Entries that don't apply are left out instead of greyed out. Show hidden files stays in the View menu (and Ctrl+H).
- **The file picker is for choosing.** Its menu no longer offers Cut, Move to trash, Open in default app or Open with, and Delete and Ctrl+X do nothing there. Rename, New folder, Copy, Paste and Copy path stay.
- **An "Empty trash…" button** at the top of the Trash, with a line saying things can be restored until then. It still asks first.
- **Menus are as wide as their entries**, so "Undo move to trash of “a long name”" isn't cut short.
- An empty "Open with" (no app for that kind of file) is left out of the menu instead of opening onto nothing.
- The Delete key no longer slips into the search box as an invisible character when nothing takes it.

## 0.13.0

Fixes from the 2026-12-09 interface and security audit.

- **Picking a named pipe no longer freezes the window.** The preview and quick look opened any file that wasn't a folder or a picture to show its first lines. On a named pipe (FIFO) that waits forever for something to write to it, so the window froze. In the file picker that stopped every app's file dialog, since one service draws them all. Only plain files are read now; a pipe or device shows its icon.
- **A file name can't run as a command through an app's right-click entry.** An entry written as `sh -c "convert %f …"` got the file name pasted into its script as it was, so a name such as `$(…).png` would have run. The name is now quoted for the shell where it lands, inside single quotes, double quotes or none, as KDE does. Thumbnailers get the same treatment.
- **Apps started from uQportal keep their portals.** The picker service switches Qt's portal use off for itself, and every app it started inherited that: Open with, Open in default app, Actions, Open terminal here and the mail app for "Send by email". A Qt app opened that way (a Flatpak one most of all) then had no portal file picker. They now start with uqportal's own setting left out. The mail app's activation token is handed to it directly instead of through uqportal's own environment.
- **Print tokens can't be guessed or borrowed.** The token Print uses to skip the print window was a counter (1, 2, 3…) that any app could use for an hour. It is now random, works only for the app that prepared it, and lasts 15 minutes. Another app can no longer send its document to the printer or file someone chose for a different app.
- **No hidden characters in names.** New, renamed and saved names may no longer contain line breaks, tabs, other control characters, or the marks that turn text around (so a program can't be named to read as `….pdf`). They read as something they aren't, including in the administrator question, and broke Copy path.
- **The system's own folders stay, even as administrator.** Besides `/` and the folders right under it, the first three levels of folders in /usr, /etc, /boot, /efi, /var, /opt, /srv and /root (`/usr/lib`, `/etc/pam.d`, `/boot/EFI/Linux`) and the home folders can't be deleted, renamed or moved away with one password. Files in them still can.
- **The preview panel hides again in the file manager** when nothing is picked, and View › Show previews turns it off there too. The split view's rule replaced the panel's own, so it always showed, as an empty box when nothing was picked.

## 0.12.0

- **The administrator question names the change, and is asked each time.** Changing a file in an administrator's folder showed "change files in this folder" and then kept the permission for about five minutes. The question now shows the change itself (copy, move, rename or delete, and the paths), and each change asks again. (Security audit 2026-12-09.)
- **Printing from portal apps in uQ's look.** uQportal answers the portal's Print interface: a Flatpak app's Print (or a GTK app's, through the portal) opens a window with the printers CUPS has and Print to file (PDF, PostScript or SVG), copies, collation, pages and page ranges, odd or even pages, pages per sheet, paper, orientation, and two-sided and colour where the printer offers them. The job goes to CUPS through libcups. A job CUPS doesn't take is logged as UQPORTAL-005 and the app is told it failed. uQportal now needs libcups.
- **"Install as app" asks in uQ's look.** uQportal answers the portal's DynamicLauncher interface: a browser's "Install as app" (or any app adding a launcher) shows the icon and the name, which you can change, and a web app's address, with Install or Cancel. GNOME Software and GNOME Web may add launchers without this window, as they ask in their own; every other app asks.
- **"Send by email" and "Share your details" without GTK.** uQportal answers the portal's Email interface by opening your default mail app (the `mailto:` default) with the addresses, subject, text and attachments filled in, and its Account interface with a window that shows the name and picture an app asks for. You can change the name or leave the picture out before sharing. A request with no mail app to open is logged as UQPORTAL-004.
- **"Show in folder" works when uQportal isn't open.** D-Bus now starts it for `org.freedesktop.FileManager1` (`uqportal --daemon`, from `io.github.asafelobotomy.uqportal.FileManager1.service`): it opens the folder with the file picked, and leaves when its window closes. Before, apps such as uqview, hauler and doesbie only reached uQportal while its window was open, and otherwise opened the folder without picking the file. With Dolphin also installed, D-Bus may start either one.
- **No crash record when the compositor is still closing at logout.** 0.11.1 checked that the screen's socket takes a connection, but at logout it can still take one for a moment while Hyprland closes. Qt then failed to set up its window system and aborted, and uQ recorded a crash. A window system that doesn't start is now logged ("the window system didn't start …; not starting") and the service leaves with exit 0; the file manager window leaves with exit 1.
- **Permission questions in uQ's look.** uQportal answers the portal's Access interface, the question xdg-desktop-portal asks before an app gets the camera or the location (OBS and Flatpak browsers' webcams, for example). It was GTK's dialog before. The question shows the app's title, text and choices; Deny holds the keyboard, so Enter never grants by accident. `uqportal enable` routes it along with the file picker.
- **An older `uqportal enable` still counts as on.** "In use" now means the file picker and Open with go to uQportal, so adding an interface doesn't turn the Settings switch off on existing installs. `uqportal status` lists the newer interfaces that aren't routed yet (`notRouted`), and the Settings page says to switch it off and on again to use them.
- **Open terminal here (Shift+F4)**, in the file manager's right-click menu too: a terminal opens in the folder on show, or in the folder right-clicked. With nothing selected, **Actions** are the folder's own (kyko's "Open in kyko", oysterAV's scan), run on the folder you are in.
- **Actions that need a terminal open one.** An app's right-click entry marked `Terminal=true` (crumbs' "Uninstall with crumbs…", which asks before it removes anything) used to run with no window to ask in; it now runs in a terminal, as in Dolphin.
- **Actions written with single quotes work.** Exec lines are split the way KDE splits them: single quotes keep everything up to the next one as written, and a backslash works as in a shell. uQ's own "Set as wallpaper" (`sh -c '…'`) was split into pieces and did nothing.
- **The terminal is the one you chose.** Apps and Actions that run in a terminal use `$TERMINAL` when it is set, then the terminal chosen in uQ Settings › Default apps (`xdg-terminals.list`, the list `xdg-terminal-exec` reads), then the first of kyko, kitty, foot, konsole, alacritty and xterm that is installed. A terminal's own way of taking a command (`X-TerminalArgExec`, `--` for kitty) is used.

## 0.11.2

- uQ's shared kits at 1.2.0. uq-theme 1.2.0 reads uQ's theme from the host's `~/.local/state/uq` when an app runs inside a Flatpak; uQportal has no Flatpak build, so its colours follow uQ's theme exactly as before. uq-consts 1.2.0 only changes the version line of its QML files here. CI's shared uQ workflows are pinned at uQ 0.3.85.

## 0.11.1

- **No more "uqportal crashed" after logging out or shutting down.** When the session ended, systemd restarted the file picker service after its screen went away, and the new copy aborted because there was no compositor to connect to. uQ recorded each one as a crash in Settings › Problems. uqportal now checks for a screen before it starts its window system and, without one, leaves quietly (exit 0, so systemd doesn't try again).

## 0.11.0

- **Format, Rename and Check and repair for drives.** Right-click a drive in the file manager's side list. Format offers exFAT (works everywhere), NTFS (Windows), FAT32 (old devices), ext4 and Btrfs, says which package adds a kind this computer can't make yet, and erases only after a button that says so (Cancel has the keyboard). It closes whatever is open on the drive first and opens the new drive after. Rename and Check and repair close the drive when its tools need that and open it again after. All of it goes through the disk service (UDisks2), so polkit asks where the drive needs it.
- **A Windows drive that opens read-only says why.** When Windows is hibernated or has Fast Startup on, the kernel opens its drive read-only to keep it safe; uQportal now says so, and what to do in Windows to write to it. ntfs-3g's "Windows is hibernated, refused to mount" gets the same explanation.
- **BitLocker drives** are named as such, and the unlock box asks for the password or the 48-digit recovery key.
- Drives show the kind people know (NTFS, exFAT, FAT, Mac (HFS+)) and "read-only" in their details; a drive of a kind this computer can't open says so in plain words.

## 0.10.2

- **Telegram shows up in Open with and can be made a default.** Its desktop id is `org.telegram.desktop`, which ends in `.desktop`, so uqportal looked for a file of that name and saved a default naming a file that doesn't exist. An id ending in `.desktop` is now tried as written, then with `.desktop` added, and a default names the installed file.

## 0.10.1

- Errors, codes and ids have a Copy to clipboard icon beside them that copies exactly what they say (uQ's uq-copy kit).

## 0.10.0

- **Search inside files.** With "Search inside files too" switched on (the view menu, or uQ
  Settings), three or more letters in the search box also find the text files that hold them,
  in the folder and the folders below, after the files named for them. Each find shows the line
  it was found on. It reads plain text of any kind (notes, Markdown, code, CSV, config), not
  PDFs or office documents. There is no index and nothing runs in the background: it reads when
  asked, skips files over 4 MB, other programs' stores (`.git`, `node_modules`, `.cache` and
  the like) and network folders, and stops at 200 finds. Off by default.

## 0.9.0

- **oysterAV's word on a folder.** With oysterAV 0.13.0 or newer installed, a file it has
  flagged is written in red with the threat's name beside it, and so is a folder with a flagged
  file somewhere inside. The bottom line says how many files in the folder are flagged, when
  oysterAV last scanned there and whether it watches the folder as files change. uQportal only
  asks (`oyst-cli status folder`, which starts no scan), once when a folder opens and at most
  every half minute; network folders aren't asked about. Without oysterAV nothing changes.

## 0.8.1

- **`uqportal --select PATH`.** Shows a file or a folder picked in the folder it is in, in the
  window that is already open when there is one. Without the flag a folder still opens in a tab.
  uQ's look=see>do_ uses it for "show in its folder".

## 0.8.0

- **Quick look.** Space on a file shows it large over the window, without starting an app: a
  picture whole, a text file's first pages (it scrolls), a video or a document as its thumbnail,
  anything else as its icon, with its name, type, size and date. The arrow keys go to the next
  file while it stays open, Enter opens the file for real, Space or Esc closes. It works in the
  file manager and in the picker other apps open.

## 0.7.2

- Two options for the file manager: **open files and folders with one click** (Ctrl+click and
  Shift+click still only pick), and **ask before moving things to the trash**. Both are off
  until you turn them on, in uQ Settings or with `uqportal config set single_click true` and
  `uqportal config set confirm_trash true`.
- The page in uQ Settings is now called "Files" (it was "File picker"): it has a File manager
  card for the two options above, and a switch for searching subfolders too.
- A setting changed in uQ Settings reaches a file manager window that is already open.

## 0.7.1

- One look for a choice, the same as in the rest of uQ (0.3.68): what is picked or current (the
  files you picked, the place and tab you are in, List or Grid, the sort order, the app in Open
  with) is a solid colour with a frame; what is under the pointer or the keyboard is a
  see-through version of it. This goes for the right-click menus, the side list, tabs, file rows
  and the Open with window.

## 0.7.0

- **Administrator's folders.** In a folder only the administrator may change (/etc, /usr/share,
  someone else's home), New folder, New file, Rename, Paste and Delete now work: the status line
  says the folder is the administrator's, and the change is made once you have typed the
  password. Only that one change runs with those rights (a small helper started through polkit);
  the window itself never does. These changes can't be undone with Ctrl+Z, and Delete there
  asks first and deletes for good, as the administrator has no trash of yours. "/" and the
  folders right under it can't be deleted or renamed this way.
- Network folders and phones work out of the box: the package now brings `gvfs` and `gvfs-mtp`
  itself (`gvfs-smb`, for Windows and NAS shares, stays optional).

## 0.6.0

- **Network folders.** Type an address in the location bar (Ctrl+L), or pick "Connect to…" in
  the side list: sftp://name@computer/folder for anything you reach with SSH, smb://computer/share
  for Windows and NAS shares (\\\\computer\\share works too). uQportal asks for the password
  itself, can keep it in the keyring, and asks before trusting a computer it hasn't seen. What
  is connected sits under Network in the side list, in the picker too, with a button to
  disconnect; titles and the path show the computer's name. Copies, moves, renames and undo
  work there as everywhere; Delete asks first, as a network folder has no trash. A phone plugged
  in by USB shows up under Network as well. This uses gvfs, the service Nautilus and Thunar use:
  install `gvfs`, plus `gvfs-smb` for shares and `gvfs-mtp` for phones.
- A folder that isn't watched for changes (network folders) is read again after you change
  something in it.

## 0.5.2

- **Archives.** "Extract here" in the right-click menu unpacks a zip, 7z, rar, tar (and its
  compressed kinds), cab or iso into the folder it is in: one thing at the archive's top comes
  out as itself, several come out together in a folder named after the archive. "Compress" packs
  what is picked into a zip, tar.gz, tar.zst, tar.xz or 7z. Both show progress with Stop, never
  write over anything (a taken name gets "(copy)"), leave nothing half-done behind, and are
  taken back by Ctrl+Z. An archive locked with a password says so; those can't be opened yet.
- Fixed: the arrow keys in the right-click menu could stop on an entry that wasn't shown.

## 0.5.1

- **Rename several things at once.** With more than one file or folder picked, F2 (or Rename in
  the right-click menu) opens a window with two ways: swap a piece of text in every name, or
  number them after one name ("Trip ##" gives Trip 01.jpg, Trip 02.jpg; each keeps its ending).
  The list shows every old name and what it becomes as you type. Nothing is renamed while two
  would get one name or a name is already taken, and one Ctrl+Z takes the whole rename back.
- Fixed: a click with Ctrl or Shift held didn't add to what was picked; it picked only the row
  clicked. This was in the picker too.

## 0.5.0

- **Two folders side by side.** F3 (or the view menu) opens a second folder beside the tab's.
  Each side says which folder it shows; the marked one is the one the bar, the keys and the menu
  work on. A click in a side or F6 switches. Drag files across, or use "Copy to other side" and
  "Move to other side" in the right-click menu. Each side keeps its own way back. The preview
  makes room while two folders are on show.
- Files dropped on the empty part of a list go into that list's folder.

## 0.4.4

- **The trash shows other drives' trashes too.** Things deleted on a USB stick or a second disk
  lie in that drive's own trash (`.Trash-<your id>`), as the desktop standard says. The Trash
  place now lists them with the home trash, and Restore, Delete for good and Empty trash work on
  them. Network drives are left out, because a look at one that has gone away can hang.

## 0.4.3

- **New from template.** Files in your Templates folder (`~/Templates`, or wherever
  `XDG_TEMPLATES_DIR` points) are in the file manager's right-click menu under "New from
  template": pick one, give it a name, and the new file starts as a copy of it. Ctrl+Z takes it
  back. The entry is only there when the folder has files in it.
- **Drop onto a place.** Files dragged onto a place in the side list (Home, a user folder, a
  bookmark, a mounted drive, the trash) go into it: moved within a drive, copied to another one,
  copied when Ctrl is held. The place lights up while files are over it.
- Fixed: uQportal could close when the folder on show was read again (a file appeared, went away
  or changed) while files were being dragged out of it. This was in the picker too.

## 0.4.2

- **Open with.** The file manager's right-click menu lists the apps that open the selected
  files, the default first. "Always open with" under them makes one the default for that kind of
  file, everywhere on the desktop (it is written to `~/.config/mimeapps.list`, the same file
  KDE, GNOME and `xdg-mime` use). It is there when everything selected is the same kind of file.
- **Apps' own right-click entries.** Entries that apps add for Dolphin (KDE service menus in
  `kio/servicemenus`), such as oysterAV's scan, crumbs' and kyko's, are under "Actions" for the
  files and folders they apply to.
- A double click or Enter now starts the default app itself, with the file, in the file's
  folder; apps that run in a terminal open in the one named in `$TERMINAL`, else the first of
  kyko, kitty, foot, konsole, alacritty and xterm that is installed. The desktop's own opener is
  the fallback when no app is set.
- Submenus in the right-click menu are drawn in the theme.

## 0.4.1

- **The trash is a place.** Trash in the file manager's side list shows what was deleted, under
  its own name, with where it came from and when. Right-click for Restore (back to where it
  was; if something else has its name now it stays in the trash and says so), Copy, Delete for
  good and Empty trash. The last two ask first, and Enter on the question cancels, because they
  are the only things in uQportal that can't be undone. Dragging files onto the list while the
  trash is open moves them to it. It is the same trash Dolphin, Nautilus and Thunar use. Trashes
  on other drives are not listed yet (they are from 0.4.4).
- **Properties** (Alt+Enter, or the right-click menu): type, size, where it is, when it was
  changed and made, its owner, and in words whether you can open and change it. A folder's size
  is counted in the background ("4.2 GB in 310 files and 12 folders") and never holds the window
  up; several selected things are added up. Other apps' "Properties" requests open it too.
- In the trash and in search results, home is written `~` so the folder a file came from fits.

## 0.4.0

uQportal's first file manager window. Dolphin stays uQ's default file manager for now; this is
there to try beside it.

- **`uqportal` opens a file manager.** It is in the launcher as uQportal, and `uqportal ~/Music`
  (or any folders, files or `file://` addresses) opens it there. It is the picker's own folder
  view, so everything the picker does works the same: search as you type, the location bar with
  Tab completion, the list and the grid of thumbnails, the preview, the side list with drives
  you can mount and eject, the right-click menu, safe copies with progress and Stop, and Undo.
  A double click or Enter opens a folder, or a file in the app set for its type.
- **Tabs.** Ctrl+T opens one, Ctrl+W closes it, Ctrl+Tab and Ctrl+Shift+Tab step through them; a
  middle click on a folder (or "Open in new tab") opens it in its own tab. Running `uqportal`
  again hands its folders to the window that is already open instead of starting a second one.
- **"Show in folder" from other apps.** While it runs, uQportal answers the call browsers and
  download managers make (org.freedesktop.FileManager1): the file's folder opens with the file
  selected. It only takes that call when no other file manager already has it.
- **Drag files onto a folder** to move them into it (they copy instead to another drive, or
  when Ctrl is held). The folder under the pointer lights up, name clashes ask first, and Ctrl+Z
  takes the move back.
- **A Type column** ("PNG image", "Plain text document") when the window is wide enough, and the
  preview names the type the same way. A click on Name, Size or Modified sorts by it, in the
  picker too.
- **A status line** with how many items the folder holds, what is selected and its size, and
  the free space on the drive. Problems show there until dismissed.
- Back and forward (Alt+Left, Alt+Right), F5 to reload, Ctrl+F to search. The window opens at
  the size it was last left at, separately from the picker.
- Fixed: Alt+Left in the picker did nothing (the key was bound twice, so neither binding ran).
- Commands are unchanged (`status`, `enable`, `disable`, `config`, `service`). A mistyped
  command is refused with the help text instead of being taken for a folder.

Still to come before it can replace Dolphin: the apps' own right-click entries, Open with, new
files from templates, network places and phones.

## 0.3.1

- **Drives you can mount and eject.** The side list's Drives now come from the disk service
  (UDisks2), so a USB stick, card or other partition shows up as soon as it is plugged in, even
  before it is mounted. A click mounts and opens it; an encrypted drive asks for its passphrase
  first. Each drive has an eject button: it unmounts, locks an encrypted drive again and powers
  a USB drive off, then says when it can be pulled out. A drive that is in use says so instead
  of failing silently. The system's own partitions stay out of the list (Computer is `/`).
  Nothing waits on a slow drive: every call to the disk service is asynchronous. Without
  UDisks2 the list falls back to what is mounted under `/run/media`, as before.

## 0.3.0

The first step of growing uQportal from a file picker into uQ's file manager: safe file jobs.

- **Nothing is replaced without asking.** Pasting onto a name that is already in the folder
  asks: Replace, Keep both ("x (copy).txt") or Skip, with both sizes and dates and which one is
  newer, and "Do the same for the others". Replace moves the old one to the trash, so even that
  can be taken back. Pasting a copy beside its original still just keeps both.
- **Undo (Ctrl+Z, and on the right-click menu)** for copy, move, rename, new file, new folder
  and move to trash, up to 30 steps back. Undo never destroys work: a copy that was edited
  since goes to the trash instead of being deleted, and nothing is moved back over something
  that has taken its place.
- **Progress and Stop.** A copy or move shows what it is doing and how far it is above the
  buttons, with Stop. Several pastes queue up instead of being refused ("Wait for the last copy
  to finish" is gone). A copy is written under a hidden part name and only gets its real name
  once it is whole, so a stopped or failed copy (a full disk, a pulled drive) leaves nothing
  half-written behind, and a move across drives removes the original only after the copy is
  complete.
- Move to trash works on a brand-new account that has no `~/.local/share` yet.
- The name is written **uQportal** wherever people read it (help text, problem texts, README).
  The command, package and paths stay `uqportal`.

## 0.2.1

- **The mouse wheel only scrolls.** In the file picker, turning the wheel with the pointer over the file-type box or a choice box changed it. The wheel now scrolls the view and never changes a control (uQ's `uq-wheel` kit, pinned in `uq/native.toml`). An open drop-down list still scrolls. The page in uQ Settings gets the same fix with uQ 0.3.65.

## 0.2.0

- The file picker opens at the size it was last left at (any app's). Where it opens is the
  window manager's: on uQ, Hyprland puts it on the requesting app's screen, centred.
- Search below the folder: two or more letters in the search box also find files in the
  folders below (breadth first, up to 500), each with where it is. "Search subfolders too" in
  the view menu (`search_below`) turns it off.
- Drag and drop: drag picked files out to any app (as file:// URIs), and drop a file from
  another app on the dialog to go to its folder with it picked (Save takes its name too).
- Recent in the side list (Open only): the files apps used lately, from the shared
  recently-used.xbel, newest first, with when each was used.
- Thumbnails of pictures, and of videos and documents that have a thumbnailer
  (ffmpegthumbnailer for videos, and any other installed thumbnailer), in the list and in a new grid view (Ctrl+1 list, Ctrl+2 grid,
  or the view menu). They come from and go to the freedesktop cache Dolphin, Nautilus, Thunar
  and Qview share (~/.cache/thumbnails), and are made off the window's thread. New settings
  `view` (list, grid) and `thumbnails`, also on the uQ Settings page.
- Folders load off the window's thread, the first rows at once: a big folder or a network drive
  that has gone away no longer freezes the dialog. A folder slow to answer says so, and the rest
  of the dialog keeps working (KDE bugs 519205, 363185 are this freeze in KDE's picker).
- Network and automounted folders (NFS, SMB, sshfs, rclone, kio-fuse, autofs) are never looked at
  on the window's thread for more than a moment: a dead start folder falls back to the last or
  Home folder, network bookmarks are listed without a look, Tab completion skips them.

## 0.1.0

- First release: uQ's file picker (Open, Save, Save files) and Open with dialog as an
  xdg-desktop-portal backend (`org.freedesktop.impl.portal.desktop.uq`), in the uQ theme.
- File manager actions in the picker: right-click menu and keys for Open in default app, Cut,
  Copy, Paste (system clipboard, shared with Dolphin/Nautilus/Thunar), Copy path, Rename,
  Move to trash, New folder, New file, Select all and Add to bookmarks; text file previews.
- `uqportal enable`/`disable`/`status`/`config`, and a File picker page in uQ Settings.
