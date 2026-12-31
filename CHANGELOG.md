# Changelog

**DUELL**
MultiMorphing Bitimbral Synthesizer
by OSCILL/R

Each release: a one-line summary, then New, Fixed, Compatibility, Install, Files.

## DUELL 1.7.3

A VELOCITY row deleted from the MATRIX stays off.

- **Fixed:** the MATRIX row VELOCITY > FILTER ENV MULTI CUTOFF, when deleted, stays off after a restart and in saved patches and multis. The row is still offered, at 0.
- **Changed:** the web editor puts this row, at 20 %, into the patches it makes itself: DX7 imports and copies of default patches.
- **Compatibility:** saved patches, multis and settings stay. A DX7 import or a copied default patch that the web editor put on the unit with 1.7, 1.7.1 or 1.7.2, and that was not saved again on the unit, has the row at 0.

## DUELL 1.7.2

A new output limiter, and the source code prepared for the Firmware Hub's VST converter.

- **Changed:** the output limiter looks 0.7 ms ahead and turns the level down in a smooth curve before a loud peak arrives. Its design comes from Clipper and SLOOP by isod89 (see CREDITS.md).
- **Changed:** the new limiter needs less processing, so some patches and multis play one more voice.
- **Changed:** the source code builds on an FM-1 hardware layer that has no input lock, as in the Firmware Hub's VST converter.
- **Compatibility:** screens, patches, multis and settings are the same as in 1.7.1. The sound comes out 0.7 ms later.

## DUELL 1.7.1

The source code is prepared for the Firmware Hub's VST converter.

- **Changed:** one build-time check in the update code runs only where the FM-1's memory map is defined.
- **Compatibility:** sound, screens, patches, multis and settings are the same as in 1.7.

## DUELL 1.7

Three oscillators in ANALOG, NOISE under every engine, a 12-slot matrix, and multis that bring back their MODE.

- **New:** ANALOG has three oscillators, on the pages ENGINE, OSC TUNE, OSC SHAPE and OSC LEVEL. Each has its own wave (SAW, SQUARE, TRIANGLE, SINE, PULSE, WAVEFOLD, SAW & TRI, PULSE & SAW, NOISE) and LEVEL; OSC 2 and OSC 3 have an INTERVAL of up to 36 semitones. DETUNE, SYNC / RING, PULSE WIDTH, FOLD and DRIVE. It takes the place of TRIO too.
- **New:** the page NOISE on every engine: COLOR (white, pink, brown) and LEVEL.
- **New:** the MATRIX has 12 slots for each part, and the destinations OSC MIX, OSC DRIVE, NOISE LEVEL and NOISE COLOR.
- **Changed:** a multi brings back its MODE, XFADE and SPLIT. SETTINGS > PLAYING > MULTI LOAD is SETS MODE at first; KEEPS MODE keeps yours.
- **Changed:** the filters are in tune in the bass, and LFOs, envelopes and GLIDE move the pitch in finer steps.
- **Changed:** loud bass is cleaner, and DELAY and CHORUS overload softly.
- **Changed:** AVAILABLE VOICES counts what DELAY costs. PHYSICAL plays one note more.
- **Changed:** USB audio runs at 44.1 kHz only.
- **Fixed:** steps of a MIDI knob got lost on CHORUS, DELAY and REVERB while the MATRIX moved the same setting.
- **Fixed:** after a power cut while saving, RESTORE could bring back an older version of a patch.
- **Compatibility:** saved patches, multis and settings stay. Patches made with ANALOG or TRIO are converted when they load. A patch saved in 1.7 shows as an empty slot in 1.6.2. On ANALOG, MIDI CC 44 to 51 move OSC 1 LEVEL, OSC 2 INTERVAL, OSC 3 INTERVAL, DETUNE, OSC 2 LEVEL, FOLD, OSC 3 LEVEL and PULSE WIDTH.

## DUELL 1.6.2

UNISON says how many voices it plays: OFF, 2x, 3x, 4x, 5x.

- **Changed:** UNISON on VOICE 1/3 has 4x and 5x in place of MAX: in MONO and LEGATO the one note plays on 4 or 5 voices. FM6 and WHEEL have OFF, 4x and 5x; PHYSICAL has OFF and 3x.
- **Compatibility:** saved patches, multis and settings stay. A patch saved with MAX plays as 5x. DUELL 1.6 and 1.6.1 play a patch saved with 4x as OFF.

## DUELL 1.6.1

ANALOG WARMTH in every MODE, and a voice count that includes every effect.

- **Changed:** ANALOG WARMTH works in DUEL too, and takes less of the processor in LAYER and STEREO.
- **Fixed:** held notes could drop on the fullest patches. AVAILABLE VOICES now counts what SPREAD, INSERT and ANALOG WARMTH really cost; with several effects on it can show 1 to 3 notes fewer than 1.6.
- **Compatibility:** saved patches, multis and settings stay.

## DUELL 1.6

Self-oscillating filters, WAVEFOLD, UNISON in chords, more bass, chords whose notes each move on their own, four step orders, and a new MORPH page on the SMK-37.

- **New:** UNISON on VOICE 1/3, apart from MODE: OFF, 2x or 3x in POLY, MONO and LEGATO (not on PHYSICAL, WHEEL and FM6); MAX in MONO and LEGATO, on every engine. A patch saved with MODE UNISON loads as MONO with UNISON MAX and sounds the same.
- **Changed:** in chord play each note follows its own velocity, key, random and envelope routes, PAN and SATURATION included.
- **Changed:** LFO 1 TRIG and LFO 2 TRIG have a third choice, EACH NOTE: every note of a chord has an LFO of its own.
- **New:** ORDER on ARP 1/3 while the arp MODE is SEQUENCE: FORWARD, REVERSE, PING-PONG or RANDOM. It is saved with the patch; the editor calls it STEP ORDER.
- **New:** ANALOG has the wave WAVEFOLD; the TWIN FILTER has BASS GUARD for LADDER and COMB; the SUB OSC has CLEAN.
- **New:** when MIDI moves a value, the header shows its name and the value. With several moving, it shows the last one.
- **New:** SETTINGS > MIDI > MIDI START/STOP, ON or OFF: OFF ignores the START and STOP of other devices. The clock still sets the tempo.
- **New:** BEND, SUS and DRIFT in the MATRIX.
- **New:** a web page for playing DUELL from an Akai MPC or Force, or a Novation Circuit Tracks.
- **Changed:** SMK-37: the MORPH page has PATCH, FILTER MACRO, MULTI RES and UNDO for each part. The pads roll.
- **Changed:** REC as the HOLD switch holds both parts, in every MODE.
- **Changed:** with ALGORITHM at BOTH, PRESETS asks for a part and changes no patch.
- **Changed:** the MULTI FILTER is set anew on 46 patches, and #81 is DX REBIRTH.
- **Changed:** RES of the MULTI FILTER, and RES 2 of the TWIN FILTER on LP, BP, HP and NOTCH, rises evenly over the whole knob, and at 100 % the filter self-oscillates. Saved sounds keep their resonance.
- **Changed:** a MORPH moves no switches.
- **Fixed:** crackles while LEVEL, an engine's knobs, FLANGER DEPTH or the COMB filter turned.
- **Compatibility:** saved patches, multis and settings stay.

## DUELL 1.5.6

DUELL in the FM-1 Live app.

- **New:** FM-1 Live: the app shows DUELL's screen and, on the FM-1, the buttons and keys held, the octave and each knob as it turns (PANEL OUT by PolarPatch, MIT).
- **Compatibility:** saved patches, multis and settings stay.

## DUELL 1.5.5

DUELL's screen in the FM-1 Big Screen app, steadier SMK-37 pads, and a CHORDS switch.

- **New:** FM-1 Big Screen: the FM-1 Big Screen app shows DUELL's screen and the panel's lights over USB, and plays the FM-1 from the app. On the SMK-37 it shows the screen.
- **Changed:** SMK-37: PAD WAIT (5 to 60 ms) and PAD STRENGTH (OFF, 5 to 25 %) in SETTINGS > PLAYING keep the pads from firing on their own (report by DanTheDane on Reddit).
- **Changed:** SETTINGS > MODULES > CHORDS, ON or OFF: OFF plays no patch's chord. The first-start guide asks for CHORDS and ARP, and SETUP 1 offers ITS OWN KEYS, CIRCUIT TRACKS, MPC/FORCE and OTHER MIDI. The SMK-37 starts with CHORDS OFF.
- **Changed:** to make room on the FM-1, USB audio recorded at 48 kHz uses a 16-bit filter, as Skiff 2.0 does.
- **Compatibility:** saved patches, multis and settings stay.

## DUELL 1.5.4

The short clicks in dense playing are gone.

- **Changed:** when you played many notes at once, the headphone and line outputs could click: a buffer of sound came a moment late and the next one was skipped. Every buffer now plays in time.
- **Compatibility:** saved patches, multis and settings stay.

## DUELL 1.5.3

The update screen shows CHECKING before WRITING, on the SMK-37 too.

- **Changed:** while DUELL is installed, the screen shows CHECKING and its percent while the unit checks the new firmware, then WRITING. The SMK-37 shows the same update screen. The credits on the unit list Skiff by illuminus5.
- **Compatibility:** saved patches, multis and settings stay.

## DUELL 1.5.2

Back to the official firmware with its own sounds, the Donner POCKET FM, and a new MPC/Force layout.

- **New:** going back to M-VAVE's official V15 puts back its own patches (after Skiff by illuminus5, GPL-3.0). The installer finds the Donner POCKET FM. MIDI PRESET MPC/FORCE plays the pads two octaves up and has a new Q-Link layout. MOTION sweeps the LFOs' speed.
- **Changed:** with both cores running, DUELL sets up the power supply as the official firmware does.
- **Fixed:** SMK-37: the five keys at each end played an octave low on patches with TRANSPOSE.
- **Compatibility:** saved patches, multis and settings stay.

## DUELL 1.5.1

The Firmware Hub finds DUELL by itself.

- **Fixed:** the unit's USB name is now FM-1 DUELL (SMK-37 DUELL on the SMK-37), so the Firmware Hub's installer finds the unit without a click on its port name, and you can install any other firmware from there. Thanks to the Reddit user whose report led to this.
- **Compatibility:** a computer that already knows the unit may keep showing it as DUELL; the Hub then still finds it after one click on that name. Saved patches, multis and settings stay.

## DUELL 1.5

ANALOG DRIFT, ANALOG WARMTH, a BBD chorus and USB HOST, on the M-VAVE FM-1 and the M-VAVE SMK-37 (Pro, Elite and MKE-P37).

- **New:** ANALOG DRIFT (VOICE 3/3, MIDI CC 17): each voice its own small differences in tuning, filter and envelope, the pitch wandering slowly; set per patch, many patches use it. ANALOG WARMTH (STEREO MASTER, SMK-37 MASTER): a warm analog colour on the whole sound, every unit starts at 17 %. BBD CHORUS: the chorus after the bucket-brigade choruses of the 80s polysynths, with HISS on or off. USB HOST (SETTINGS > MIDI): a USB MIDI keyboard or controller plays DUELL with no computer, through a powered USB hub; notes, controllers, pitch bend, program change and clock come in, and DUELL shows the device's name. MIDI clock out over USB with Start and Stop. MORPH in the editor: each part's MORPH fader with ROLL A, ROLL B and UNDO.
- **Changed:** FM-1 key velocity on all 27 keys. The editor sets SCALE, ROOT and OFF-SCALE. Long values on the screen stay bold. ALGORITHM on a multi shows PART 1, BOTH or PART 2 as the page title. LFO 1 DEPTH and LFO 2 DEPTH are matrix destinations again. OCTAVE goes from -4 to +4. Pitch bend and the mod wheel on the SMK-37, and aftertouch on the FM-1, also go out over MIDI.
- **Fixed:** the edited mark "*" shows only after you change something. SMK-37: the five keys at each end play other synths over MIDI too; on the ROLL A and ROLL B pads, how hard you press sets how far the roll goes.
- **Compatibility:** saved patches, multis and backups load; a patch saved before 1.5 loads with ANALOG DRIFT at 0. Saved patches keep their chorus settings and play with the new chorus.
- **Install:** save a backup, use the installer page, and make a new backup with 1.5.

## DUELL 1.3.7

The same firmware as 1.3.6, built and signed by GitHub.

- **Fixed:** the source builds on the Firmware Hub's VIBE FM converter (an imitated FM-1): the SMK-37 switches get their FM-1 values and a save uses the plain flash erase when the converter's hardware layer has no LED-keeping erase. 1.3.6 fixed only the first of these errors.
- **Install:** nothing changes on the unit; the FM-1 and SMK-37 packages are the same code as 1.3.6. Updating is not needed.

## DUELL 1.3.6

The same firmware as 1.3.5, built and signed by GitHub.

- **New:** GitHub builds the four packages from the source at the release tag and signs them (the Firmware Hub's shared fm1-build workflow); the Hub shows "Built from source on GitHub". The source also builds on an imitated FM-1, so the Hub's VIBE FM plugin build works again.
- **Install:** nothing changes on the unit; updating from 1.3.5 is not needed.

## DUELL 1.3.5

DUELL now runs on the M-VAVE SMK-37 (Pro, Elite and MKE-P37) as well as the M-VAVE FM-1.

- **New:** DUELL on the SMK-37: both parts on one screen, KNOB 1 to 4 for part 1 and KNOB 5 to 8 for part 2 on every page; the faders set each part's LEVEL and MORPH; the 16 pads are PERFORM's effects while the keys keep playing notes; the keys split at F#4 in STEREO and DUEL (SPLIT moves it), GLOBE + CHN 1 or CHN 2 plays one part alone; a start-up guide for its buttons. One installer page for every unit picks the package of the keyboard you connect, and takes the SMK-37 Elite's official V16 for the way back; the editor works with the SMK-37 and opens the FM-1 Cheat Sheet or the SMK-37 Cheat Sheet, for the connected unit; an SMK-37 Cheat Sheet.
- **Changed:** PAN shows L 100, CENTER, R 100.
- **Fixed:** PERFORM DRIVE is never louder than the dry sound.
- **Install:** save a backup, use the installer page, and make a new backup with 1.3.5.

## DUELL 1.3.3

A small update for the M-VAVE FM-1: a few updates and small fixes.

- **Changed:** each multi remembers ALGORITHM, and it comes back after power-on; MACROS 1/2 and 2/2 have PART 1 / BOTH / PART 2, like MORPH. A " *" after the patch name while the sound differs from the saved patch; a part of a multi that is not an exact patch shows the multi's name. HOLD stays as you set it when a sound loads. The patches, multis and patterns a slot holds until you save over it are called "default". The CHORD list starts with MAJ (DIA3, DIA7 at the end). M16 is SLOW THAW. Flat EQ on the patches and multis, except the basses (a gentle treble cut and a small low lift).
- **Fixed:** INSERT and SAT work on the whole sound with SPREAD up; a full-screen message when the unit plays on one core.
- **Install:** save a backup, use the installer page, and make a new backup with 1.3.3.

## DUELL 1.3.2

A small update for the M-VAVE FM-1: the screen reader says more.

- **Changed:** the screen reader says the names of patterns and multis on SAVE > PATTERNS and SAVE > MULTIS, and the three rows of TOOLS (issue #2, thanks @woodjackmusic-JD); LOFI's AVAILABLE VOICES shows what it really plays with everything on.
- **Install:** save a backup, use the installer page, and make a new backup with 1.3.2.

## DUELL 1.3.1

A small update for the M-VAVE FM-1: DUELL can now speak.

- **New:** screen reader support with Charles Vestal's FM-1 Screen Reader page (USB, Chrome or Edge): the page and its knobs, each knob as you turn it, SETTINGS rows, messages, questions and the first-start guide, through your own screen reader or the page's voice; silent without the reader page (issue #2, thanks @woodjackmusic-JD). The web emulator speaks too.
- **Install:** save a backup, use the installer page, and make a new backup with 1.3.1.

## DUELL 1.3

An update for the M-VAVE FM-1. It plays with Novation Circuit Tracks and Akai MPC / Force out of the box, and adds MACROS and your own PERFORM knobs.

- **New:** MIDI PRESETS for Novation Circuit Tracks and Akai MPC / Force, picked at the first start; MACROS (TIMBRE, ENV MACRO, FILTER MACRO, CHARACTER, MOTION) on HOME, with SEL held and on MIDI CC 56 to 62; your own PERFORM knobs 2, 3 and 4; MORPH as a mod matrix destination.
- **Changed:** SETTINGS in seven sections with one key rule on every page; VELOCITY > FILTER ENV set in each patch; ANALOG PULSE WIDTH; TRIO INTERVAL 2 and 3 to plus or minus 36 semitones; LOFI shows more AVAILABLE VOICES; the web pages have the DUELL look.
- **Fixed:** MIDI notes follow the part's TRANSPOSE (issue #4, thanks @thecandybars); the installer's backup, and the way back takes the V15 or V16 download (issue #5, thanks @jaggednz); a matrix route to MORPH no longer costs voices; PERFORM BALANCE, ANALOG PULSE WIDTH and MIDI LEARN screen details.
- **Install:** save a backup, use the installer page, and make a new backup with 1.3.

## DUELL 1.2

An update for the M-VAVE FM-1. Up to 16 voices a part from one shared voice pool over both cores, and it works with newer FM-1 units.

- **New:** one shared pool of voices for both parts over both cores; the limit of 8 voices a part is gone (up to 16 a part, FM6 up to 12, 6 while the TWIN FILTER is COMB, VOICE no longer held to 4); the number on the screen is what really plays.
- **New:** each part's AVAILABLE VOICES shows how many more notes that part can play right now and drops when the other part plays; a key on a part that shows 0 takes the oldest note of the part that holds more.
- **Fixed:** no crackle when chords start, when knobs or MIDI CCs move or when the MORPH fader moves; WAVE chords in CHORD mode play clean; ANALOG clicks on loud parts; a rare WHEEL freeze with 8 voices; the panel lights stay on during saves; FM6's OP pages come right after the EDIT pages; updated SCALE and CHORD keyboards; UI improvements (two-digit voice numbers in the header, a steady voice number with the arp, lines under each parameter, text on its baseline).
- **Fixed:** newer FM-1 units with the UC25HQ80 flash chip can save and update; the installer finds any FM-1 whatever its MIDI port is called; other FM-1 firmwares can be installed from DUELL.
- **Install:** save a backup, use the installer page, and make a new backup with 1.2.

## DUELL 1.1

An update for the M-VAVE FM-1. The whole user interface is redesigned, so you see more at a glance, and PERFORM, STRUM and MORPH have new things to play with.

- **New:** the whole user interface is redesigned; the part marker in the header shows the available voices in POLY and M, L or U in MONO, LEGATO and UNISON; the quick pages GLO, SEQ, REC, ENV, LFO and EDIT look and behave the same in PERFORM as outside it; the matrix and the CYCLE, SUB and TWIN MOD cards show each value as it sounds at the current morph position, and matrix names are written out in full.
- **New:** STRUM on the CHORD page (OFF, or 1 to 100ms between the notes of a chord, saved with the patch); on the PERFORM page the SELECT knob is the balance between the two parts; SPLIT starts on the middle key.
- **New:** MORPH: ROLL is chained (each roll continues from the sound that end has now, UNDO goes back up to two rolls), End B is saved and loaded exactly as it sounds, the SMART and WILD randomizers are reworked.
- **New:** parameter locks are recorded by turning any knob while REC is armed, with a PARAMETER LOCKS list; TRANS + and TRANS - move a whole pattern by a semitone, SHIFT < and SHIFT > move it in time; swing runs from 50 to 75 percent.
- **Install:** save a backup, use the installer page, and make a new backup with 1.1.

## DUELL 1.0

The first full release: everything of the 0.2.33 test beta, named 1.0 (no beta label on the unit, in the installer or in the editor). The firmware code is the one of the 0.2.33 test build T0233 apart from the version strings and one change: the release build runs part 2 on the second core by default.

- **New:** part 2 plays on core 1 from every power-on, with the automatic fallback to one core (a start that fails, a misread, a stall or a crash leaves that session or the next start on one core). The release build has no BENCH menu, no TEST screen and no USB serial console.
- **What 1.0 is:** the 128 default patches (levelled by TRIM, #25 DRIVEN SAW new), the 15 default multis with a MORPH End B rolled by the firmware's own ROLL B, one list of 32 patterns, the MULTI and TWIN filters, the update screen while the firmware installs (DUELL, WRITING, percent, a 20-segment bar, DO NOT SWITCH OFF), KEY VELOCITY (off by default) and AFTERTOUCH (on).
- **Install:** the package is `duell-1.0.fwsc` (identity FM-1_901); back up first, then use the installer page.
