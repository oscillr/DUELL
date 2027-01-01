# Installing DUELL 1.7.3

**DUELL**
MultiMorphing Bitimbral Synthesizer
by OSCILL/R

> **Install DUELL at your own risk.** Back up first. No warranty. DUELL is not affiliated with M-VAVE, and M-VAVE's firmware is not distributed here. Read [RECOVERY.md](RECOVERY.md) first.
>
> The installer page is <https://oscillr.github.io/DUELL/install/>; the package `duell-1.7.3.fwsc` is attached to the [release](https://github.com/oscillr/DUELL/releases) (compare its SHA-256 with the `SHA256SUMS` file there). If the page ever shows "DUELL firmware is not yet released", no package was found and the install flow stays hidden.

## What you need
- An M-VAVE FM-1, or an M-VAVE SMK-37 (Pro, Elite or MKE-P37).
- A computer with **Chrome or Edge** (the installer uses WebMIDI with SysEx; Safari and Firefox will not work).
- A **data** USB cable. Some cables only charge.
- Nothing to download for DUELL: the installer page loads the package itself (see "The file" below). Only for the way back you need M-VAVE's official file (V15 or V16).

## Flash checklist
1. Data USB cable, plugged **straight into the computer**. No hub, no dock.
2. **Back up first** (step 2 below).
3. Close other programs that use MIDI (DAWs, other browser tabs).
4. **Do not interrupt** the write: do not unplug, close the tab or let the computer sleep.
5. When it says Done, **switch the FM-1 off and on** before you use it.

## The file
The installer page is `duell/web/install/index.html`. It keeps Felucca's install method (the running firmware stages an update loader, the loader writes the package) and works with a file that **`duell/tools/build.py`** builds:

| Command | File written to `duell/build/` |
|---|---|
| `tools/build.py --release` (recommended) | `duell-<VERSION>.fwsc` (e.g. `duell-1.7.3.fwsc`; the version is the `VERSION` file; a 0.x.y test version is named `duell-<VERSION>-beta.fwsc`), plus a folder `release-<VERSION>/` with the package, the app, `SHA256SUMS`, licences |
| `tools/build.py` (no flag) | the same package, without the release folder |

Every build also writes `duell-latest.fwsc` (the same file) and `duell-version.json` next to it.

(The package is named `duell-...`; the older name `felucca-0.1-beta.fwsc` is still found by the installer page. The device shows the version as "DUELL 1.7.3" (the `VERSION` file). Build steps: [duell/BUILDING.md](../duell/BUILDING.md).)

The page reads the version from `duell-version.json` and looks for **`duell-latest.fwsc` next to itself** (then `duell-<VERSION>.fwsc`, then the older names `duell-0.1-beta.fwsc`, `felucca-0.1-beta.fwsc`) (in `duell/web/install/`). If it is not there, the page shows the notice **"DUELL firmware is not yet released"** and keeps the install flow hidden; the flow appears when the file exists. It accepts only a Felucca-loader package (identity `FM-1_9xx`, which `tools/build.py` makes `FM-1_901`), and it shows the SHA-256 so you can compare it with `SHA256SUMS`.

To view the page, serve the folder `duell/web/` with any static web server, for example `python3 -m http.server -d duell/web 8000`, and open `http://localhost:8000/install/`. (Opening the file straight from disk does not work, because the page loads modules.) The same page is published at <https://oscillr.github.io/DUELL/install/> (GitHub Pages), which loads the package attached to the latest release.

## The three cards
The installer page has three separate action cards, each with its own button, progress bar, status line and result line:
- **BACK UP** (step 2): reads the unit and saves a file. Nothing is written to the FM-1.
- **INSTALL DUELL** (step 5): writes DUELL. Shown only when a DUELL package is found or chosen. The bar says "Writing DUELL".
- **RETURN TO OFFICIAL FIRMWARE** (the section "Go back to the official firmware"): writes the official M-VAVE firmware back and removes DUELL. It has its own amber border and warning ("This writes the official M-VAVE firmware back. DUELL will be removed. Keep the cable connected until DONE."), and its bar says "Writing official firmware".

While one of them runs, a coloured banner at the top says which ("BACKING UP", "INSTALLING DUELL" or "RETURNING TO THE OFFICIAL FIRMWARE: do not unplug or close this page until it says DONE"), the other two buttons, the file pickers and the checklist are locked (grey, with a note), and the browser asks before the tab is closed. A progress bar appears only in the card that is running. A failure message stays in the card that failed: press the same button again and do not unplug.

## Steps
1. **Checklist.** Tick the four boxes on the page.
2. **Back up.** Press "Save a backup file". It downloads a `DUELL-backup-DATE.json`. Limits: it works only if the FM-1 already runs Felucca or DUELL (not the official firmware). The file holds the patches, multis, patterns, user wavetables, settings and the current music; the restore is on the editor's Backup page.
3. **The file.** The page loads the DUELL package that sits next to it; you do not choose it. (Only the official M-VAVE file for the way back is chosen by hand.)
4. **Connect** the FM-1 and allow MIDI/SysEx in the browser.
5. **Install.** Wait for "Done".
6. **Switch the unit off and on**, then hold HOME and open SYSTEM > ABOUT to see the version (DUELL 1.7.3). While the firmware is written the unit shows the update screen (DUELL, WRITING, the percent, a bar and DO NOT SWITCH OFF); a dark screen does not mean the write has stopped.

If anything stops: replug the cable and press Install again. The device stays in update mode until the write is finished. See [TROUBLESHOOTING.md](TROUBLESHOOTING.md) and [RECOVERY.md](RECOVERY.md).

## Keep or erase your data
- **A reinstall keeps your data.** Installing DUELL again, even after going back to the official firmware, does not touch the area where the unit keeps its saved data, so it comes back as you left it: your settings, patches, multis and patterns.
- **Choose your sounds while installing:** the Install card asks which sounds the unit plays afterwards.
  - **DUELL** starts from scratch with DUELL's own sounds: your patches, multis, patterns and settings are erased after the install.
  - **DUELLGANGER** loads that library after the install: it replaces your patches, multis and patterns. On a unit that ran another firmware, everything that firmware had saved is erased first.
  - **Keep my own sounds** updates DUELL and erases nothing.

  The page checks what the FM-1 runs and says it next to "Check the unit". A unit that runs DUELL starts on "Keep my own sounds", any other unit on "DUELL". Your own choice always wins. The line under the choices says what happens to the sounds on the unit. When something is erased, the page shows "Erasing your data ..." after the unit has restarted into DUELL (the card stays locked: do not unplug). If the unit cannot be reached or refuses (for example while it is playing), the card says that the install itself succeeded, that your data was **not** erased, and to use SETTINGS > SYSTEM > ERASE DATA.
- **Choose other sounds later:** open the editor's [Backup page](https://oscillr.github.io/DUELL/editor/backup.html), pick DUELL or DUELLGANGER and press Load. It replaces the patches, multis and patterns; your settings stay. The page makes a safety backup first.
- **To start from scratch any time:** on the unit, hold HOME, go to SYSTEM > ERASE DATA, press OCT+ and confirm with OCT+ (OCT- or any page button cancels).
- **What is erased:** the settings (theme, scale, MIDI channels, favourites, preferences), the autosave, all your saved patches (every slot holds the patch it came with again), your multis and your pattern slots. DUELL's own patches, multis M01 to M16 and patterns come back, and the unit starts as new (VIOLET, LAYER, M01). **Not erased:** the FM6 voice bank and the firmware itself.
- **It cannot be undone: back up first** (step 2). The backup holds your multis and patterns too.

## Return to the official firmware
1. Download the official FM-1 firmware (`FM-1.fwsc`, **V16** today, or V15) yourself from M-VAVE: <https://www.m-vave.com/download>. This project does not host M-VAVE's files.
2. On the installer page, choose that file under "Return to the official firmware". It is checked in your browser (size and SHA-256 must match the unmodified V15 or V16; nothing is uploaded). If the FM-1 shows Failed -5, that version does not fit your unit: nothing was written, DUELL is still there; choose the other version. If you installed a custom bootloader (for example with M-Flasher), going back also stops with "Failed -5". Nothing on the unit is changed. In M-Flasher, choose "Put back the stock bootloader" with the same official file, then go back again.
3. Press "Back up and return to the official firmware" in the amber RETURN card. The page saves a backup first (if the unit runs DUELL), then writes the official firmware. All progress shows in that card only, under an amber banner. Keep the cable connected until the card says "Done. The official firmware is back. Switch the unit off and on." Then switch the unit off and on.

Your DUELL data cannot be opened by the official firmware. This path is the same method as for installing. It has worked on the author's unit about three times; it is untested on other units.

## SMK-37 (Pro, Elite, MKE-P37)

DUELL 1.7.3 also runs on the M-VAVE SMK-37. Each model has its own package (`duell-1.7.3-smk37-pro.fwsc`, `duell-1.7.3-smk37-elite.fwsc`, `duell-1.7.3-smk37-mke.fwsc`), and the same installer page picks the one for the keyboard you connect: it asks the unit (or its update mode) which model it is.

- **Install:** the same steps as above, with the SMK-37 connected. After a clean install the unit shows a start-up guide for its buttons.
- **Back to the official firmware:** on the installer page, the SMK-37 Elite's official `SMK-37 Elite_016.fwsc` from M-VAVE (<https://www.m-vave.com/download>) is accepted under "Return to the official firmware". For the SMK-37 Pro and the MKE-P37 use M-VAVE's own updater: DUELL's update mode answers to it with the keyboard's own name.
- **SMK-37 Cheat Sheet:** <https://oscillr.github.io/DUELL/cheatsheet/smk37/>
