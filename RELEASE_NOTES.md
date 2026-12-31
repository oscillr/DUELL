# DUELL 1.7.3

**DUELL**
**MultiMorphing Bitimbral Synthesizer**
**by OSCILL/R**

DUELL 1.7.3 runs on the M-VAVE FM-1 (also sold as the Donner POCKET FM) and the M-VAVE SMK-37 (Pro, Elite and MKE-P37).

## Changed in 1.7.3
- A VELOCITY row you delete from the MATRIX stays off.

## Changed in 1.7.2
- Loud chords sound smoother.
- Some patches and multis play one more voice.
- The source code is prepared for the Firmware Hub's VST converter.

## New in 1.7
- **THREE OSCILLATORS.** The ANALOG engine has three oscillators, each with its own wave and level. Tune OSC 2 and OSC 3 to any interval. SYNC, RING and DRIVE make them rougher.
- **NOISE EVERYWHERE.** Put white, pink or brown noise under any engine. It goes through the same filters and envelope as the rest of the sound.
- **BIGGER MATRIX.** More slots for each part, and new destinations: OSC MIX, OSC DRIVE, NOISE LEVEL and NOISE COLOR.

## Changed in 1.7
- The filters are in tune in the bass.
- LFOs, envelopes and GLIDE move the pitch smoothly.
- Loud bass is cleaner.
- DELAY and CHORUS overload softly.
- A multi brings its own MODE, XFADE and SPLIT. SETTINGS > PLAYING > MULTI LOAD keeps yours.
- PHYSICAL plays more notes.
- AVAILABLE VOICES counts DELAY.
- USB recording runs at 44.1 kHz.

Saved patches, multis and settings stay. Patches made with TRIO play on ANALOG. A patch saved in 1.7 shows as an empty slot in earlier versions.

Everything since 1.6 is in the [changelog](https://github.com/oscillr/DUELL/blob/main/CHANGELOG.md).

## Read this before you flash
- **Install at your own risk.** Back up first. No warranty (GPL-3.0). Use a data USB cable straight into the computer and never interrupt the write.
- **SMK-37:** each model has its own package (Pro, Elite, MKE-P37). The installer page takes the SMK-37 Elite's official `SMK-37 Elite_016.fwsc` for the way back. For the SMK-37 Pro and the MKE-P37, use M-VAVE's own updater to go back.
- DUELL is **not affiliated with M-VAVE**. M-VAVE's firmware is **not distributed here**: to go back you download it yourself from M-VAVE (<https://www.m-vave.com/download>).
- Recovery notes: [docs/RECOVERY.md](https://github.com/oscillr/DUELL/blob/main/docs/RECOVERY.md).

## Assets
| File | What |
|---|---|
| `duell-1.7.3.fwsc` | the FM-1 package (the installer page loads this one) |
| `duell-1.7.3-smk37-pro.fwsc` | the SMK-37 Pro package |
| `duell-1.7.3-smk37-elite.fwsc` | the SMK-37 Elite package |
| `duell-1.7.3-smk37-mke.fwsc` | the MKE-P37 package |
| `SHA256SUMS` | checksums |

`SHA256SUMS` on the release page lists the checksum of each package.

## Links
- Installer: <https://oscillr.github.io/DUELL/install/>
- Web editor: <https://oscillr.github.io/DUELL/editor/>
- Emulator: <https://oscillr.github.io/DUELL/emu/>
- FM-1 Cheat Sheet: <https://oscillr.github.io/DUELL/cheatsheet/>
- SMK-37 Cheat Sheet: <https://oscillr.github.io/DUELL/cheatsheet/smk37/>
- Akai MPC, Force and Circuit Tracks: <https://oscillr.github.io/DUELL/midi/>

Known limits: [docs/KNOWN_LIMITS.md](https://github.com/oscillr/DUELL/blob/main/docs/KNOWN_LIMITS.md). Bugs: the [report form](https://github.com/oscillr/DUELL/issues/new/choose).
