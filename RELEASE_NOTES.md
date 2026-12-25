# DUELL 1.6.2

**DUELL**
**MultiMorphing Bitimbral Synthesizer**
**by OSCILL/R**

DUELL 1.6.2 runs on the M-VAVE FM-1 (also sold as the Donner POCKET FM) and the M-VAVE SMK-37 (Pro, Elite and MKE-P37).

## Changed in 1.6.2
- UNISON goes up to 4x and 5x in MONO and LEGATO: one note on 4 or 5 voices. Patches saved with MAX play as 5x.

## Changed in 1.6.1
- ANALOG WARMTH colours the sound in every MODE, DUEL included.
- AVAILABLE VOICES counts every effect, so every note it shows plays, on the fullest patches too. With several effects on, the number can be 1 to 3 notes lower.

## New in 1.6
- **SELF-OSCILLATION.** Turn RES up to 100 % and the filter whistles a clean tone of its own, on the MULTI FILTER and on the TWIN FILTER. CUTOFF sets its pitch.
- **WAVEFOLD.** A new wave for the ANALOG engine, with its own FOLD control: from a soft triangle to bright, metallic folds.
- **UNISON CHORDS.** UNISON 2x and 3x thicken every note you play, in POLY, MONO and LEGATO. 4x and 5x stack 4 or 5 voices on one note in MONO and LEGATO. UNISON DETUNE spreads them.
- **MORE BASS.** BASS GUARD keeps the low end under the LADDER and COMB filters. CLEAN sends the SUB OSC around both filters.

## Changed in 1.6
- In a chord every note moves on its own: velocity, key, random and the envelopes shape each note wherever the matrix sends them, PAN and SATURATION included. With TRIGGER at EACH NOTE, every note starts its own LFO.
- The sequencer plays its steps FORWARD, REVERSE, PING-PONG or in RANDOM order.
- SMK-37: the MORPH page has PATCH, FILTER MACRO, MULTI RES and UNDO for both parts.
- Turning a knob while you play stays smooth: LEVEL, the engine controls, FLANGER DEPTH and the COMB filter included.
- When MIDI moves a value, the header shows its name and the value.
- Many patches have a newly set MULTI FILTER, and #81 is DX REBIRTH.
- A page for playing DUELL from an Akai MPC or Force, or a Novation Circuit Tracks: <https://oscillr.github.io/DUELL/midi/>.
- The matrix has pitch bend and the sustain pedal as sources, and ANALOG DRIFT as a destination.
- MIDI START/STOP decides whether other devices start and stop DUELL.
- REC as the HOLD switch holds both parts in every MODE.
- With ALGORITHM at BOTH, PRESETS asks which part you mean.
- MORPH glides the sound and leaves the switches where you set them.
- RES of the MULTI FILTER and the TWIN FILTER rises evenly over the whole knob.

Saved patches, multis and settings stay.

Everything since 1.5 is in the [changelog](https://github.com/oscillr/DUELL/blob/main/CHANGELOG.md).

## Read this before you flash
- **Install at your own risk.** Back up first. No warranty (GPL-3.0). Use a data USB cable straight into the computer and never interrupt the write.
- **SMK-37:** each model has its own package (Pro, Elite, MKE-P37). The installer page takes the SMK-37 Elite's official `SMK37-Elite-V16.fwsc` for the way back. For the SMK-37 Pro and the MKE-P37, use M-VAVE's own updater to go back.
- DUELL is **not affiliated with M-VAVE**. M-VAVE's firmware is **not distributed here**: to go back you download it yourself from M-VAVE (<https://www.m-vave.com/download>, for the SMK-37 <https://open.m-vave.com>).
- Recovery notes: [docs/RECOVERY.md](https://github.com/oscillr/DUELL/blob/main/docs/RECOVERY.md).

## Assets
| File | What |
|---|---|
| `duell-1.6.2.fwsc` | the FM-1 package (the installer page loads this one) |
| `duell-1.6.2-smk37-pro.fwsc` | the SMK-37 Pro package |
| `duell-1.6.2-smk37-elite.fwsc` | the SMK-37 Elite package |
| `duell-1.6.2-smk37-mke.fwsc` | the MKE-P37 package |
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
