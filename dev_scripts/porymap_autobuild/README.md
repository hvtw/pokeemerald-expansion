# Porymap auto-build

Rebuilds `pokeemerald.gba` automatically after you save in Porymap, and shows a Windows
notification saying whether the build worked. Reload the ROM in your emulator afterwards.

- Install once with `dev_scripts/porymap_autobuild/install.sh`. It runs as the systemd user
  service `porymap-autobuild`, which starts whenever WSL starts (opening the project in Porymap
  starts WSL), so no terminal needs to be open.
- It watches the files Porymap saves (maps, layouts, tilesets, wild encounters, heal locations,
  region map) and builds 2 seconds after they stop changing. It only builds while `porymap.exe`
  is running, so git operations and text-editor edits don't start builds.
- The build output is in `build/porymap_autobuild.log`.
- Status / log: `systemctl --user status porymap-autobuild`, `journalctl --user -u porymap-autobuild -f`.
- Turn it off: `systemctl --user disable --now porymap-autobuild`.
