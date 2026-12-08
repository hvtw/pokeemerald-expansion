#!/usr/bin/env python3
"""Rebuild the ROM whenever Porymap saves.

Polls the files Porymap writes (maps, layouts, tilesets, encounters, ...) and,
once they have stopped changing for a moment, runs `make`. Only builds while
porymap.exe is running, so git checkouts and text-editor edits don't trigger
builds on their own. Shows a Windows notification with the result.

Runs as the systemd user service `porymap-autobuild` (see install.sh), or by hand:
    python3 dev_scripts/porymap_autobuild/porymap_autobuild.py
"""

import base64
import datetime
import os
import subprocess
import sys
import time

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

# Everything Porymap can save. Generated files (events.inc, header.inc, ...) are
# git-ignored, and only files git sees are watched, so builds don't retrigger.
WATCHED = [
    "data/maps",
    "data/layouts",
    "data/tilesets",
    "data/event_scripts.s",
    "src/data/tilesets",
    "src/data/region_map",
    "src/data/wild_encounters.json",
    "src/data/heal_locations.json",
    "include/constants/metatile_labels.h",
]

POLL_SECONDS = 1.0
# Porymap writes many files per save; wait until it's done.
QUIET_SECONDS = 2.0
MAKE_ARGS = ["make", f"-j{os.cpu_count() or 4}"] + sys.argv[1:]
LOG_PATH = os.path.join(REPO, "build", "porymap_autobuild.log")
POWERSHELL = "/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"
TASKLIST = "/mnt/c/Windows/System32/tasklist.exe"


def Snapshot():
    files = subprocess.run(
        ["git", "ls-files", "-co", "--exclude-standard", "-z", "--"] + WATCHED,
        cwd=REPO, capture_output=True, check=True).stdout.split(b"\0")
    snap = {}
    for f in files:
        if not f:
            continue
        try:
            st = os.stat(os.path.join(REPO, os.fsdecode(f)))
        except FileNotFoundError:
            continue
        snap[f] = (st.st_mtime_ns, st.st_size)
    return snap


def PorymapRunning():
    try:
        out = subprocess.run([TASKLIST, "/FI", "IMAGENAME eq porymap.exe", "/NH"],
                             capture_output=True, timeout=15).stdout
    except (OSError, subprocess.TimeoutExpired):
        # Can't ask Windows; build anyway rather than silently doing nothing.
        return True
    return b"porymap.exe" in out.lower()


def Notify(title, body):
    def Quote(s):
        return "'" + s.replace("'", "''") + "'"
    script = f"""
[Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, ContentType = WindowsRuntime] > $null
$x = [Windows.UI.Notifications.ToastNotificationManager]::GetTemplateContent([Windows.UI.Notifications.ToastTemplateType]::ToastText02)
$t = $x.GetElementsByTagName('text')
$t.Item(0).AppendChild($x.CreateTextNode({Quote(title)})) > $null
$t.Item(1).AppendChild($x.CreateTextNode({Quote(body)})) > $null
$n = [Windows.UI.Notifications.ToastNotification]::new($x)
[Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier('{{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}}\\WindowsPowerShell\\v1.0\\powershell.exe').Show($n)
"""
    encoded = base64.b64encode(script.encode("utf-16-le")).decode()
    try:
        subprocess.run([POWERSHELL, "-NoProfile", "-NonInteractive", "-EncodedCommand", encoded],
                       cwd="/mnt/c/Windows", capture_output=True, timeout=30)
    except (OSError, subprocess.TimeoutExpired) as e:
        print(f"Notification failed: {e}", flush=True)


def Build():
    start = time.monotonic()
    print(f"{datetime.datetime.now():%H:%M:%S} Porymap saved; running {' '.join(MAKE_ARGS)}", flush=True)
    os.makedirs(os.path.dirname(LOG_PATH), exist_ok=True)
    with open(LOG_PATH, "w") as log:
        result = subprocess.run(MAKE_ARGS, cwd=REPO, stdout=log, stderr=subprocess.STDOUT)
    secs = time.monotonic() - start
    if result.returncode == 0:
        print(f"Build OK ({secs:.0f}s)", flush=True)
        Notify("ROM rebuilt", f"Porymap changes are in pokeemerald.gba ({secs:.0f}s). Reload the ROM in your emulator.")
    else:
        with open(LOG_PATH, errors="replace") as log:
            lines = log.read().splitlines()
        errors = [l for l in lines if "error" in l.lower()] or lines[-1:] or ["(no output)"]
        print(f"Build FAILED ({secs:.0f}s):\n" + "\n".join(errors[:10]), flush=True)
        Notify("ROM build failed", errors[0][:200] + "\nFull log: build/porymap_autobuild.log")


def Main():
    print(f"Watching Porymap files in {REPO}", flush=True)
    baseline = Snapshot()
    last_seen = baseline
    last_change = None
    while True:
        time.sleep(POLL_SECONDS)
        try:
            snap = Snapshot()
        except subprocess.CalledProcessError as e:
            print(f"git ls-files failed: {e}", flush=True)
            continue
        if snap != last_seen:
            last_seen = snap
            last_change = time.monotonic()
        if last_change is None or time.monotonic() - last_change < QUIET_SECONDS:
            continue
        last_change = None
        if snap == baseline:
            continue
        # Changes made during the build are caught on the next pass.
        baseline = snap
        if PorymapRunning():
            Build()
        else:
            print("Files changed but Porymap isn't running; not building.", flush=True)


if __name__ == "__main__":
    Main()
