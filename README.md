# Blop (by Obsimo)

Firmware for the **M-VAVE FM-1** synthesizer: one-finger chord grids, chord rhythms (with pads), an arpeggiator, a bass
with its own riffs, a small drum kit with sidechain, glide and reverb, a looper, twelve songs, MIDI in and out, and a
little creature that swims on the screen and follows your chords. By Obsimo / OSR Records, built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp).

Status: runs on real FM-1s (this fork's author plays it on one), in the simulator and in the browser. It is still a
young firmware: installing is at your own risk, and the installer can put M-VAVE's own firmware back.

Everything is documented in English:

| File | What is in it |
| --- | --- |
| [CHEATSHEET.md](CHEATSHEET.md) | Every control on one page: knobs, pages, shortcuts, MIDI CC chart |
| [MIDI.md](MIDI.md) | MIDI in from a keyboard, MIDI out (channels), clock, foot controller |
| [VERSIONS.md](VERSIONS.md) | Every version, what changed, how it was tested |
| [CHANGES.md](CHANGES.md) | What changed since Blop 1.1.0, by theme |
| [SCALES.md](SCALES.md) | The scales, the microtones, the SCALE page |
| [SOUNDS-AND-DRUMS.md](SOUNDS-AND-DRUMS.md) | The sounds, drums and basses, and where they come from |
| [BLOP-MAP.html](BLOP-MAP.html) | A visual map of the pages and shortcuts (open it in a browser) |
| [CREDITS.md](CREDITS.md) | Who built what Blop stands on |

## Quick start

1. Install the firmware (see [Install](#install)).
2. Play the 27 keys: each key is a chord of the current **grid** (white keys are safe chords, black keys are spices).
3. Turn **ALGORITHM** to pick a rhythm: the chord keeps playing, the same key again stops it. Page 2 of the rhythms
   (**HOME + ALGORITHM**) starts with the **PADs**: a sustained chord with no pulse.
4. Turn **PRESET** to pick a sound, and raise DRUMS on the MIXER page (**EDIT**, then K3) for a beat.
5. Press **ARP** to open the arpeggiator: pick a MODE and play a chord.

## What it does

- **Chord grids:** 38 grids of 8 + 5 chords; a scale mode (MAJOR, MINOR, DORIAN, MIXOLYDIAN, HARM MINOR, LYDIAN,
  LOCRIAN, and the Middle Eastern HIJAZ, HIJAZ 6TH, HITZASKIAR, USSAK, BAYATI, SHUR, RAST, OUSAK, NAHAWAND, SABA, with
  optional microtones, a drone and a notes mode: see [SCALES.md](SCALES.md)) where the white keys are the scale's seven
  chords on the song key; SUS2 / SUS4 for the next chord.
- **Rhythms:** 32 chord rhythms in two pages (page 1 is the original 16; page 2 has the pads and 12 more), and a MAIN 2 page (HOME on the main page) with the rhythm, strum, density and swing together.
- **Arpeggiator:** 10 modes, 6 rates (triplets included), 1 to 4 octaves, gate, 10 rhythm patterns, accent, mono or
  poly (2 to 4 voices), random rests and octave jumps. Each song keeps its own arpeggiator settings.
- **Sounds:** 64 sounds in 8 families (pads, keys, plucks, analog, dark wave, **ARP** plucks and bells for the arpeggiator, and **SYNTHS** leads, stabs and pads). **Bass:** 30 sounds and 53 riffs, with triplet and 6/8 riffs. **Drums:** 112
  patterns (triplet, 6/8 and double hi-hat patterns included), 10 kits, and a sidechain that pumps the chords.
- **Looper and songs:** record a chord loop, store 12 songs (SAVE + a white key), back them up over USB.
- **Effects:** tape echo (synced to the tempo, with a little tape flutter), phaser, Juno chorus, cloud hall, rotary, chorus 2, plate and hall reverbs.
- **MIDI:** a keyboard on the 1/8" MIDI IN jack plays the chords and its knobs change the settings; MIDI clock in
  (a host's tempo leads) and out; MIDI out over USB on separate channels (chord 1, bass 2, synth groove and arpeggio 3,
  drums 10); a foot controller for PLAY / STOP and songs.
- **A second synth:** each song can store a preset number for a FMini-1 and send it (bank + program change) when it loads.
- **The creature:** a pufferfish on the screen that swims to the chord, swells on the rhythm and gets squashed by the
  sidechain.

## Controls

One function per control, no shift key; a few hidden shortcuts need **HOME** held. The full list is in
[CHEATSHEET.md](CHEATSHEET.md).

| Control | Function |
| --- | --- |
| The 27 keys | Chords of the grid: same note name, same chord (C5 = the 8th chord). White keys are safe, black keys are spices. Below C4 an octave lower, above C5 an octave higher |
| SELECT | Chord grid (38) |
| ALGORITHM | Rhythm (32, two pages of 16). OFF: the chord sounds only while the key is down. Any rhythm: the chord keeps playing (latch); the same key again stops it. **HOME + ALGORITHM**: the other page of rhythms |
| PRESET | Sound (64 in 8 families; the family is shown) |
| K1 / K2 / K3 / K4 | The four settings of the page on screen, always shown at the bottom. Main page: sound, cutoff, glide, note length |
| FX | FX page (tape echo, phaser, Juno, cloud). Again: FX 2 (rotary, chorus, plate, hall) |
| SCL | CHORDS page: key, voicing, richness, scale |
| ENV | GROOVE page: BPM, swing, density, sidechain |
| LFO | BASS page: sound, level, riff, filter |
| GLO | DRUMS page: kick, snare, hi-hat, rim. Again: DRUMS 2 (pattern, kit, tom, clap) |
| EDIT | MIXER page: synth, bass, drums, master. Again: DECOR (creature, eyes, backdrop, extra) |
| ARP | ARP page: mode, rate, range, gate. Again: ARP 2 (pattern, accent, voices, spice) |
| SEQ | SEQ page (the looper): length, sound, rhythm, strum |
| (a page button, pressed again) | Its second page if it has one, then back to the main page |
| HOME | Back to the main page; on the main page, MAIN 2 (rhythm, strum, density, swing); again, back. Held: the help screen |
| SAVE | A step back: the creature in its bowl, the music heard from outside the room |
| SAVE + a white key (C4 to G5) | Songs 1 to 12: hold the key 1.5 s to store the setup and its loop, tap it to load it |
| REC / PLAY | Record a chord loop / play and stop it |
| OCT- / OCT+ | Octave |
| HOME + REC (hold 3 s) | Back to the first-start settings (a countdown; let go early = nothing) |
| HOME + SCL | SCALE: GRID (the grids) / your last scale |
| HOME + OCT- | SUS: sus2, sus4, nothing, for the next chord |
| HOME + OCT+ | CPU meter: load, peak, dropouts |
| HOME + LFO | MIDI MAP: STANDARD, KEYSTEP 37, OFF |
| HOME + EDIT | MIDI channel in: ALL, 1 to 16 |
| HOME + ENV | MIDI OUT state (see [MIDI.md](MIDI.md)) |

On the first start there are no drums, no effects and a light reverb. When you raise the drums, the first pattern is
KICK ONLY. The sidechain (ON by default) pumps on the pattern's kicks as soon as the drums are above 0, even if the
kick itself is at 0.

The screen: a black creature with glowing eyes, seen close up like a screen photograph (a pixel grid, a moire). It
swims to the chord (left / right = the key, up / down = the pitch, with the glide), swells on the rhythm, is squashed
by the sidechain, and every kick sends a ripple. The water changes colour with the chords. Cutoff = clear or dark
water, reverb = glowing points, delay = echoes. It sleeps when nothing plays.

Settings save themselves 4 seconds after the last change, when no chord is playing.

## MIDI

- **MIDI in (the 1/8" jack):** a MIDI keyboard plays the chords like the FM-1's keys, in their real octaves, and its
  knobs (CC) change the settings. See [MIDI.md](MIDI.md); the CC chart is in [CHEATSHEET.md](CHEATSHEET.md).
- **MIDI out (USB):** the chord on channel 1, the bass on channel 2, the synth groove and the arpeggiator on channel 3,
  the drums on channel 10 (General MIDI), so a computer can record them on separate tracks. HOME + ENV chooses what
  is sent (whole notes, as played, clock only, octave shifts, one channel). The FM-1 has no MIDI out jack: the cable
  is the USB-C.
- **MIDI clock:** Blop follows the MIDI clock that arrives (USB or jack): the host's tempo replaces the BPM (the GROOVE
  page shows "124 SYNC") and the rhythms, the arpeggiator, the bass and the drums lock to its beats. When the host stops
  or sends no clock, Blop goes on alone at the last tempo. Blop also sends clock, Start and Stop while it plays. In
  Ableton: Preferences, Link / Tempo / MIDI, the output line of "Blop FM-1", tick **Sync**.
- **Foot controller:** CC 80 (also 83, 64 to 67) = PLAY / STOP, CC 81 / 82 = previous / next song, program change 0
  to 11 = song 1 to 12, CC 11 (expression pedal) = master level.

## Install

Download the `.fwsc` of the version you want (the Releases page, or build it below), connect the FM-1 by USB-C, close
other MIDI apps, then:

    python3 fm1-base/tools/fm1_install.py blop.fwsc

You can also install from Chrome or Edge with the web installer built from this repository (`site/`). The installer
can put M-VAVE's own firmware back. To save your songs and settings first (and restore them later):

    python3 fm1-base/tools/fm1_backup.py backup my-songs.blopbak --magic BLOP
    python3 fm1-base/tools/fm1_backup.py restore my-songs.blopbak --magic BLOP

## Build the firmware

The easiest way: push this repository to GitHub. The workflow `.github/workflows/build.yml` downloads JieLi's build
tool and the AC79 SDK, runs the simulator tests, then builds `build/blop.fwsc`. Download it from the Actions tab,
under "Artifacts".

On a Mac, `tools/build_mac.sh` does the same in a Docker container (Docker Desktop must be running), and
`tools/build_mac.sh v64-name` also keeps the result in `versions/v64-name/`.

Locally (Linux x86-64):

    git clone --recursive <this repository> && cd osr1
    python3 fm1-base/tools/build.py . --host            # the simulator
    build/host/blop_host tests/basic.txt build/host      # tests, screenshots, sounds
    fm1-base/tools/get_toolchain.sh && fm1-base/bsp/tools/get_sdk.sh
    JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/.jieli/ac79-sdk python3 fm1-base/tools/build.py .
    tools/build_web.sh                                   # the browser version (Zig)

The tests are scripts for the simulator (`tests/*.txt`): `basic`, `midi_in`, `scale`, `sus`, `loadstop`, `foot`,
`midi_out_channels`, `arp`, `rhythm_pages`, `main2`, `octave_follow`, `drum_triplets`, `bass_triplets`, `orange_preset`, `maqam_scales`, `maqam_micro`, `maqam_song` and `maqam_bend`.

## Files

- `app.c`: controls, grids, the 240 x 240 screen, settings, songs
- `dsp/engine.c`: the sound engine (sub / FM / plucked-string voices, filter, envelopes, sequencer, arpeggiator, kick,
  sidechain, chorus, delay, reverb)
- `data.h`, `analog.h`, `patterns.h`: sounds, rhythms, grids, drum patterns and kits
  (`data.h` was first generated from the browser prototype with `node tools/gen_data.mjs`, then edited by hand)
- `prototype/`: the original browser prototype (its interface text is still in French)
- `tests/`: the simulator test scripts
- `tools/`: build scripts

## CPU load

The real firmware, run in the [fm1-emu](https://github.com/joakimeriksson/fm1-emu) chip emulator (emulated clock at
240 MHz), spent **18 to 19 % of its time in the audio interrupt** with a held chord (the SYRUP sound), kick and sidechain
included; the real FM-1 runs at about 360 MHz. Later measurements on a real unit, with the heaviest bass sounds, a big
kit and every effect at maximum, were 50 to 58 %, with no dropouts in 30 seconds. The CPU meter (HOME + OCT+) shows the
load on your own unit.

## Licence

OSR-1 is free software under **GPL-3.0-only** (see `LICENSE`). The code stays public: anyone can study it, change it and
redistribute it under the same licence. It may therefore take code from other FM-1 firmwares under the GPL (Felucca,
Clipper...); every borrowing is credited in `CREDITS.md`.

The files of fm1-base and felucca-bsp stay under MPL-2.0 (compatible with the GPL). The installable package contains
three files of JieLi's AC79 SDK (Apache-2.0).
