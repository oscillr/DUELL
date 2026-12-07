# DUELL 1.5.6

**DUELL**
**MultiMorphing Bitimbral Synthesizer**
**by OSCILL/R**

DUELL 1.5.6 runs on the M-VAVE FM-1 (also sold as the Donner POCKET FM) and the M-VAVE SMK-37 (Pro, Elite and MKE-P37).

## New in 1.5.6
- **FM-1 Live.** The [FM-1 Live](https://apps.apple.com/app/fm-1-live/id6836087409) app (iPhone, iPad, Mac and Android) shows DUELL's screen and, on the FM-1, the buttons and keys you hold, the octave and each knob as you turn it.

## New in 1.5.5
- **FM-1 Big Screen.** DUELL's screen on your computer or phone: the [FM-1 Big Screen](https://github.com/pfkellogg/fm1-big-screen-builds) app shows the screen and the panel's lights, and you can play the FM-1 from the app. On the SMK-37 it shows the screen.

## Changed in 1.5.5
- SMK-37: PAD WAIT and PAD STRENGTH keep the pads from firing on their own. Thanks to DanTheDane on Reddit, whose report led to this.
- CHORDS can be switched off for the whole unit: every key then plays one note. The first-start guide asks for it, together with ARP, and asks whether you play DUELL's own keys or other MIDI. On the SMK-37 chords start off.

## Changed in 1.5.4
- No more short clicks in the sound when you play many notes at once: on the headphone and line outputs, every buffer of sound now plays in time.

## Changed in 1.5.3
- While DUELL is installed, the screen shows CHECKING and its percent while the unit checks the new firmware, then WRITING.
- The SMK-37 shows the same update screen.
- The credits on the unit list Skiff by illuminus5.

## New in 1.5.2
- **Back to the official firmware, sounds included.** Going back from DUELL to M-VAVE's official V15 now also puts back the official firmware's own patches, so every patch has its name and its sound again. The way it is done comes from Skiff by illuminus5.
- **Donner POCKET FM.** The installer finds the Donner POCKET FM too: it is the FM-1 under another name.
- **MPC and Force.** With MIDI PRESET MPC/FORCE the pads play in DUELL's range, and the 16 Q-Links have a new layout: VOLUME, PAN, MORPH, FILTER MACRO, MULTI RESONANCE, CHARACTER, ENV MACRO, MOTION, the four sends, TIMBRE, TWIN BLEND, KILL and SPACE.
- **MOTION** speeds the LFOs up when you turn it right and slows them down when you turn it left.

## Changed in 1.5.2
- With both cores running, DUELL sets up the unit's power supply exactly as the official firmware does, which keeps some units steadier.
- SMK-37: the five keys at each end play at the right pitch on patches with TRANSPOSE.

## Changed in 1.5.1
- The Firmware Hub finds DUELL by itself: the unit's USB name is now FM-1 DUELL (SMK-37 DUELL on the SMK-37), so installing any other firmware from the Hub needs no extra click. Thanks to the Reddit user whose report led to this.

## New in 1.5
- **ANALOG DRIFT.** Every voice gets its own small differences in tuning, filter and envelope, and its pitch wanders slowly, like the voices of an analog polysynth. It is set per patch, and many patches already use it. MIDI CC 17 controls it.
- **ANALOG WARMTH.** A warm, rich analog colour on the whole sound. Every unit starts at 17 %.
- **BBD CHORUS.** A new chorus modelled on the bucket-brigade choruses of the classic 80s polysynths: two sweeping delay lines, the soft top end and a faint hiss. HISS switches the hiss off if you want it clean. Your saved patches keep their chorus settings and now play with the new chorus.
- **USB HOST.** Plug a USB MIDI keyboard or controller straight into DUELL, no computer needed. Turn USB HOST on and connect the device through a powered USB hub. Notes, controllers, pitch bend, program changes and clock come in as they do from a computer, and DUELL shows the name of the device it found.
- **MIDI CLOCK OUT.** DUELL now sends its tempo over USB: start the sequencer and a second synth or a drum machine follows, Start and Stop included.
- **MORPH in the editor.** Each part has its MORPH fader in the editor, with A and B at its ends, ROLL A, ROLL B and UNDO, and it follows the unit when you move it there.

## Changed
- FM-1: key velocity now works on all 27 keys, the top 7 included.
- The editor sets SCALE, ROOT and OFF-SCALE (SETTINGS > PLAYING).
- Long values on the screen stay bold when they get smaller.
- ALGORITHM on a multi shows PART 1, BOTH or PART 2 as the page title, with an arrow pointing at the part.
- The edited mark "*" shows only after you change something.
- LFO 1 DEPTH and LFO 2 DEPTH are matrix destinations again.
- OCTAVE goes from -4 to +4.
- Pitch bend and the mod wheel on the SMK-37, and aftertouch on the FM-1, now also go out over MIDI.
- SMK-37: the five keys at each end now play other synths over MIDI too.
- SMK-37: on the ROLL A and ROLL B pads, how hard you press sets how far the roll goes.

Everything since 1.3 is in the [changelog](https://github.com/oscillr/DUELL/blob/main/CHANGELOG.md).

## Read this before you flash
- **Install at your own risk.** Back up first. No warranty (GPL-3.0). Use a data USB cable straight into the computer and never interrupt the write.
- **SMK-37:** each model has its own package (Pro, Elite, MKE-P37). The installer page takes the SMK-37 Elite's official `SMK37-Elite-V16.fwsc` for the way back. For the SMK-37 Pro and the MKE-P37, use M-VAVE's own updater to go back.
- DUELL is **not affiliated with M-VAVE**. M-VAVE's firmware is **not distributed here**: to go back you download it yourself from M-VAVE (<https://www.m-vave.com/download>, for the SMK-37 <https://open.m-vave.com>).
- Recovery notes: [docs/RECOVERY.md](https://github.com/oscillr/DUELL/blob/main/docs/RECOVERY.md).

## Assets
| File | What |
|---|---|
| `duell-1.5.fwsc` | the FM-1 package (the installer page loads this one) |
| `duell-1.5-smk37-pro.fwsc` | the SMK-37 Pro package |
| `duell-1.5-smk37-elite.fwsc` | the SMK-37 Elite package |
| `duell-1.5-smk37-mke.fwsc` | the MKE-P37 package |
| `SHA256SUMS` | checksums |

`SHA256SUMS` on the release page lists the checksum of each package.

## Links
- Installer: <https://oscillr.github.io/DUELL/install/>
- Web editor: <https://oscillr.github.io/DUELL/editor/>
- Emulator: <https://oscillr.github.io/DUELL/emu/>
- FM-1 Cheat Sheet: <https://oscillr.github.io/DUELL/cheatsheet/>
- SMK-37 Cheat Sheet: <https://oscillr.github.io/DUELL/cheatsheet/smk37/>

Known limits: [docs/KNOWN_LIMITS.md](https://github.com/oscillr/DUELL/blob/main/docs/KNOWN_LIMITS.md). Bugs: the [report form](https://github.com/oscillr/DUELL/issues/new/choose).
