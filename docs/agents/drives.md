# Drives and the drive menu

Moved from AGENTS.md. Read before touching `core/drives`, `core/drivetools` or the side list's drive entries.

Drive menu (`DriveMenu`, `FormatPopup`, `src/core/drivetools.cpp`): Rename (SetLabel), Format (Block.Format with tear-down) and Check and repair (Filesystem.Repair) on a drive's right-click in the file manager (`Sidebar.manageDrives`). After an unmount the list is stale for a moment, so they reopen with `mountNow`, and say their note once it is open (opening a folder hides what was said before). `sh tests/gui/drivetools.sh build shots` is its root rig (real udisksd, a loop stick renamed and formatted as NTFS, then checked), not in CI; a kernel without NTFS opens the result through ntfs-3g.

Drives: `sh tests/gui/drives.sh build shots` runs the side list against a real udisksd with
loop devices. It needs root in a privileged container (udevd must run before udisksd starts, or
udisksd sees no devices) and is not in CI; the encrypted-drive half needs dm_crypt in the kernel.
