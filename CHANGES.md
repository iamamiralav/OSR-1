# What changed since Blop 1.1.0

## Later additions (v72 to v79)

The full version-by-version log is in [VERSIONS.md](VERSIONS.md); the scales are in [SCALES.md](SCALES.md).

- **A second synth follows your songs (v72, v73):** each song stores a preset number for a FMini-1 (or any synth that takes
  bank select CC 32 and a program change on channel 1). **HOME + PRESET** picks it (the screen shows `ORANGE 008` and the
  preset's name, and the synth switches at once), **HOME + SELECT** jumps by category, SAVE + a song key stores it. Loading
  a song sends the bank and program over USB. Songs stored before keep working and send nothing until stored again.
- **Middle Eastern scales (v74):** HIJAZ, HIJAZ 6TH, HITZASKIAR, USSAK, BAYATI, SHUR, RAST, OUSAK, then NAHAWAND and SABA (v75)
  after LOCRIAN in the SCALE list. MIDI CC 89 now spans 18 scale positions instead of 8.
- **Microtones and the SCALE page (v75, v78):** press SCL twice. PLAY (chords or notes), MICRO (off by default), DRONE and its
  level. The arpeggiator uses a scale's descending notes when it goes down. See [SCALES.md](SCALES.md).
- **Levels (v76):** the arpeggio is 30 % quieter and PLAY = NOTES is half the synth level.
- **The scale page is kept in each song (v77):** PLAY, MICRO, DRONE and its level.
- **A pitch bend for single microtone notes (v79):** with PLAY = NOTES and MICRO on, the cents go out as a pitch bend
  (+-2 semitones) on channel 1.
- **Tests:** `orange_preset`, `maqam_scales`, `maqam_micro`, `maqam_song` and `maqam_bend` join the others in
  `tools/build_mac.sh` and the workflow. The song store has a new format ("SLT7"); songs of every older version are read and kept.

## Later additions (v64 to v71)

The full version-by-version log is in [VERSIONS.md](VERSIONS.md).

- **MAIN 2 (v64, v66):** HOME on the main page opens a second main page: K1 RHYTHM (all 32 rhythms in one list), K2 STRUM,
  K3 DENSITY, K4 SWING; HOME again goes back. A button pressed with HOME held is always a combo and never changes the page.
- **HOME + ALGORITHM fixed for a real knob (v65):** one turn sends several detents. Clockwise now always goes to rhythm
  page 2 and counter-clockwise to page 1.
- **Drums:** 26 new patterns (v66) with claps, toms and drum-machine styles; **triplet patterns (v68)**: a pattern of 12 ticks
  a bar, three to the beat, laid across the 16th steps, so MIDI clock and tempo lead them; **6/8 patterns (v69)**; **a double
  hi-hat (v70)**: a `d` in a pattern's hat row plays the hat twice (6/8 BALLAD DH and five more). 112 drum patterns in all.
- **Bass (v69):** 8 triplet and 6/8 riffs (SHUFFLE, 12/8 WALK, 6/8 PULSE, 6/8 ROLL, TRIPLET ACID, AFRO 6/8, TRIPLET OCT,
  DOO-WOP): 53 riffs in all.
- **Tape echo (v69):** a little more wow and a second, faster flutter, with no knob. The echo time was already synced to the BPM.
- **The chords follow the keys up to four octaves (v67):** the octave shift was clamped to two octaves, so a MIDI keyboard's
  high keys stopped rising when OCT+ or the keyboard's octave buttons were used too.
- **16 new sounds (v71):** an **ARP** family (BELL ARP, GLASS PLUCK, RAIN ARP, SPARKLE ARP, WARM PLUCK, SOFT KEYS, MOOG
  PLUCK, ACID ARP) and a **SYNTHS** family (BIG PULSE, HOOVER, OB STAB, SYNTHWAVE, TRANCE CHORD, ENSEMBLE, GLASS CHOIR,
  WARM BLANKET): 64 sounds in 8 families, levels matched by measurement.
- **Tests:** `main2`, `octave_follow`, `drum_triplets` and `bass_triplets` join the others in `tools/build_mac.sh` and the workflow.

## Later additions (v51 to v63)

The full version-by-version log is in [VERSIONS.md](VERSIONS.md).

- **Arpeggiator (v59 to v61):** the **ARP** button opens it. MODE (OFF, UP, DOWN, UP-DOWN, DOWN-UP, RANDOM, WALK, JUMP,
  PINKY, CHORD), RATE (1/4 to 1/32, triplets included), RANGE (1 to 4 octaves), GATE; on ARP 2: PATTERN (10 rhythms laid
  over the arpeggio, with rests, accents and quick repeats), ACCENT, VOICES (MONO, POLY 2 to 4) and SPICE (random rests
  and octave jumps). It plays the chord you hold on the same step grid as the drums (an outside MIDI clock leads it).
  Each song stores its own arpeggiator settings; a restart has it off.
- **Rhythm pages and pads (v63):** the rhythms are now 32, in two pages of 16. **HOME + ALGORITHM** switches the page.
  Page 2 starts with **PAD, PAD SWELL, PAD BREATH and PAD PULSE**: a chord tied across the bar line with a slow attack,
  no pulse, latched like any rhythm (the drums and the bass go on). It also has SLOW PULSE, SOFT OFFBEAT, GALLOP, DOTTED,
  CHOP, BOUNCE, PUSH, ONE DROP, SOFT QUARTERS, ROLLING, SHUFFLE 2 and LONG BREAK.
- **A tidier menu (v62):** pressing a page button again goes to its second page, then back to the main page: **FX** (FX,
  FX 2), **GLO** (DRUMS, DRUMS 2), **ARP** (ARP, ARP 2), **EDIT** (MIXER, DECOR). HOME + FX and HOME + GLO still work.
  The mixer moved from ARP to EDIT.
- **MIDI out on separate channels (v53 to v58):** the chord on channel 1, the bass on channel 2, the synth groove and the
  arpeggiator on channel 3, the drums on channel 10 (General MIDI). HOME + ENV has ten states: whole notes (default),
  whole notes + the bass groove, whole notes + all grooves, as played, clock only, bass octave shifts, and one channel
  (everything on channel 1, bass at C0, drums at C1).
- **MIDI foot controller (v51, v52):** CC 80 (also 83, 64 to 67) = PLAY / STOP, CC 81 / 82 = previous / next song,
  program change 0 to 11 = song 1 to 12, CC 11 (expression pedal) = master level. It also works from USB. A CC or
  program change that nothing maps is shown on the screen.
- **Tests:** `tests/foot.txt`, `tests/midi_out_channels.txt`, `tests/arp.txt` and `tests/rhythm_pages.txt` join the others in
  `tools/build_mac.sh` and in the GitHub workflow.
- **Documentation:** the README, CREDITS and every guide are in English; the version log covers every version.

## Later additions (v34 to v50)

The full version-by-version log is in [VERSIONS.md](VERSIONS.md).

- **MIDI out over USB:** notes as whole chords (default), as played, or **CLOCK ONLY** (HOME + ENV); **MIDI clock out** (24 per quarter, Start and Stop) so another FM-1 or a drum machine follows the tempo.
- **Scales play the key's own chords:** with a SCALE selected, the seven white keys are the scale's chords on the song KEY (F# minor 7th: F#m7 G#m7b5 Amaj7 Bm7 C#m7 Dmaj7 E7). Changing the KEY moves them. Before, the keys were the natural notes and only the chord type followed the key.
- **SUS:** HOME + OCT- arms SUS2, then SUS4, for the next chord (one-shot); recorded in loops and songs.
- **A loop that wraps into the same chord** (F#m | Dmaj7 | B7sus2 | F#m) now hits at the start of that bar, so the last bar is heard.
- **Chord changes** fade in 12 ms (was 4 ms): no more pop at a chord change.
- **A loaded song starts nothing** and stops what was playing: PLAY or a key starts it.
- **CPU meter** (HOME + OCT+) shows a big banner for 6 s.
- **Backup and restore** of the settings and the 8 songs over USB (`tools/fm1_backup.py`).
- Tests: `tests/scale.txt`, `tests/sus.txt`, `tests/loadstop.txt` join `basic.txt` and `midi_in.txt` in `tools/build_mac.sh`.

## Later additions (v10 to v33)

Every control is in [CHEATSHEET.md](CHEATSHEET.md), a visual map is in [BLOP-MAP.html](BLOP-MAP.html), and the sounds, drums and
bass with their sources are in [SOUNDS-AND-DRUMS.md](SOUNDS-AND-DRUMS.md).

- **Pages:** HOME is the synth page (SOUND, CUTOFF, GLIDE, LENGTH). New pages: MIXER (ARP: synth, bass, drums, master),
  SEQ (looper: length up to 4 bars, transpose, order, sound), DRUMS (pattern, kick, snare, hi-hat), DRUMS 2 (HOME + GLO: rim, clap, tom,
  cowbell), GROOVE 2 (HOME + ENV: strum). MIDI channel moved to HOME + EDIT.
- **Content:** 48 sounds (new ANALOG and DARK WAVE families), 21 bass sounds with 29 patterns, 40 drum patterns, 4 more drum voices.
- **Scales:** LYDIAN and LOCRIAN added (8 in all). **Song shown:** the song loaded or stored last shows at the bottom of the screen. **Effects (echo, phaser, Juno, cloud) apply to the synth only;** the bass and drums stay dry.
- **Looper** (REC / PLAY), 12 songs with on-screen banners, a scale selector, a CPU meter (HOME + OCT+).
- **Fixes:** the short dip when changing chord with GLIDE off; DENSITY could not return to 0; saves from older builds are migrated.
- Measured on a real FM-1: worst case with heavy pad, bass, drums and all effects at maximum is about 75% CPU, no dropouts.


Tested in the host simulator (`tests/basic.txt`, `tests/midi_in.txt`, run by the workflow) and on a real FM-1 (a newer
unit, UC25HQ80 flash) with a MIDI keyboard on the MIDI IN jack.

## Blop 1.1.0 and now, side by side

| | Blop 1.1.0 (original) | Now |
| --- | --- | --- |
| **MIDI IN jack (1/8")** | Ignored: every message dropped | Notes play the chords; CCs change the settings; clock followed |
| **Newer FM-1s (UC25HQ80 flash)** | Refused updates ("stopped after 0 requests") and lost their settings at power-off | Update directly, settings saved (fm1-base 4587fda → 317cb86) |
| **A keyboard's octaves** | — | C3–C6 at the FM-1's pitch, beyond: an octave lower / higher |
| **A keyboard's chord mode** | — | Counts as one note (the lowest); latch and press-again-to-stop keep working |
| **Light, short presses** | — | Always play |
| **MIDI controllers (CC)** | — | Every setting, with a chart (MIDI.md); 4 knobs reach all (CC 16–19 = the page's K1–K4) |
| **MIDI MAP** | — | HOME + LFO: STANDARD (default) / OFF |
| **MIDI CHANNEL** | — | HOME + ENV: ALL (default) / 1–16 |
| **Chords** | The grids only: each key is a slot in a progression | ★ **SCALE** (CHORDS page K4): GRID, or MAJOR / MINOR / DORIAN / MIXOLYDIAN / HARM MINOR, where the key you press is the root. HOME + SCL toggles |
| **STRUM** | CHORDS page K4 | CC 118 (SCALE took the knob; the value is kept) |
| **Memories** | One setup (saved by itself) | ★ **8 memories**: SAVE + hold a white key 1.5 s = store, SAVE + tap = recall |
| **SAVE button** | The bowl, on press | The bowl, on release (unless a memory was used) |
| **Own defaults** | — | Optional `my_setup.h`: MIDI map, scale, key, the jack's octave |
| **Building on a Mac** | — | `tools/build_mac.sh` (Docker) |

Unchanged: the FM-1's own keys and controls (except K4 of the CHORDS page), the sounds, rhythms, bass, drums, effects,
the screen and the creature; USB clock in and MIDI out.

## Details

- **MIDI IN.** `app_tick` dropped everything not from USB (`if (port != PORT_USB) continue;`). The jack's notes and
  CCs now go through two small rings to the main loop (the tick is an interrupt); notes play as key presses.
- **Newer FM-1s.** On units with the UC25HQ80 flash, fm1-base before e75b072 (2026-11-04) left `flash_ok` at 0: saves
  stayed in RAM and the update entry ignored the upgrade command. The submodule is now at 317cb86.
- **Notes that come together** wait 8 ms for each other; a release plays a note still waiting (a short press is never
  lost).
- **Settings:** `root` (the scale), `midimap` and `midich` use the settings struct's three spare bytes, so settings
  saved by 1.1.0 stay valid. The memories are a new store object (`OBJ_SLOTS`, at 0xDA000).
- **Tests:** `tests/midi_in.txt` covers notes, octaves, chord mode, short presses, latch, CCs, presets, channel,
  scales, strum and memories.
