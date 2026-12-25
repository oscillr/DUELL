# VOICE controls: when each one is heard (DUELL 1.6.2)

The editor hides a control that cannot be heard in the current setting and shows the reason in its place (`web/editor/layout.js` `voiceWhy`).
The unit itself shows every VOICE card all the time; nothing on the unit changed.

| Editor label (unit label) | What it does | When it is heard | When the editor hides it |
| --- | --- | --- | --- |
| VOICES (VCE) | POLY: chords, one voice per key. MONO: one note, every new key restarts the envelopes. LEGATO: one note, a key pressed while another is held glides there without a restart | always | never |
| NOTE PRIORITY (PRIO) | Which held key sounds when only one note can: LAST pressed, LOWEST, HIGHEST (`mono_pick`) | MONO, LEGATO | VOICES is POLY |
| VOICE ALLOCATION (ALLOC) | Which free voice a new note takes: ROTATE goes round the voices, REUSE takes the free voice whose last pitch is nearest (`voice_alloc`) | POLY with GLIDE at 0 | VOICES is not POLY; or GLIDE is above 0 (then a note always takes the nearest voice, as REUSE: ALLOC changes nothing) |
| UNISON | OFF, 2x, 3x: a note's oscillators run two or three times inside its one voice, in POLY, MONO and LEGATO (`voice_stk.h`; not on PHYSICAL, WHEEL and FM6). 4x and 5x: the one note of MONO and LEGATO on 4 or 5 voices (`mono_play`); FM6 and WHEEL have OFF, 4x and 5x, PHYSICAL has OFF and 3x | always | never |
| UNISON DETUNE (DTUNE) | How far the unison voices are spread in pitch, up to about +-40 cents at the outer voices | UNISON is not OFF | UNISON is OFF |
| GLIDE (GLD) | The slide from the last pitch to the new one. In POLY each voice glides from the pitch it played last; in MONO every note glides; in LEGATO only between held keys. It also sets the speed of the arpeggiator's TARGET moves and of a step's SLIDE | always (0 is off) | never |
| GLIDE MODE (GLMOD) | RATE: the same speed for every interval (a wide jump takes longer). TIME: the same time for every interval (`glide_set`) | GLIDE above 0 | GLIDE is 0 |
| STEREO SPREAD (SPRD) | The voices alternate left and right around PAN (`fx.c` `spread_on`) | POLY, and MONO or LEGATO with UNISON 4x or 5x (not in the output MODE DUEL, where the unit hides it too) | VOICES is MONO or LEGATO without UNISON 4x or 5x |
| PATCH LEVEL (TRIM) | The sound's own loudness, saved with the patch | always | never |


