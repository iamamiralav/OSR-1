# Blop: MIDI in from a keyboard

Plug a MIDI keyboard into the FM-1's 1/8" (3.5 mm) **MIDI IN** jack (TRS). Blop then plays from it as from its own keys,
and a controller's knobs can change its settings. Every control on one page: [CHEATSHEET.md](CHEATSHEET.md).

## Notes

- A note plays the chord of the FM-1 key with the same name (C4 = the FM-1's C4 key).
- Octaves: a keyboard's three middle octaves (**C3 to C6**, a 37-key keyboard as it comes) sound where the FM-1's keys
  do; an octave beyond them (the keyboard's own octave buttons) plays an octave lower or higher.
- With a rhythm on (ALGORITHM), a chord keeps playing (latch); the same key again stops it, as on the FM-1.
- Several notes at once (a keyboard's chord mode) count as one: the lowest. Light, short presses always play.
- Any channel by default (see MIDI CHANNEL). Notes from USB are not played: they could be Blop's own coming back
  from the computer.

## SCALE (CHORDS page, K4; HOME + SCL)

**GRID** (default): Blop's chord grids, as always. **MAJOR, MINOR, DORIAN, MIXOLYDIAN, HARM MINOR**: the key you press is
the chord's root, and the chord is the one the scale gives on that degree of the song key (KEY, CHORDS page K1).
HOME + SCL switches between GRID and the last scale. On the FM-1's keys and from MIDI alike.

In KEY = C:

| You press | C | D | Eb | E | F | G | Ab | A | Bb | B |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| MAJOR | **C** | Dm | Eb | Em | **F** | **G** (G7) | Ab | Am | Bb | Bdim |
| MINOR | **Cm** | Ddim | **Eb** | E | Fm | Gm | **Ab** | Adim | **Bb** | Bdim |
| DORIAN | **Cm** | Dm | **Eb** | E | **F** | Gm | Ab | Adim | **Bb** | Bdim |
| MIXOLYDIAN | **C** | Dm | Eb | Edim | **F** | Gm | Ab | Am | **Bb** | Bdim |
| HARM MINOR | **Cm** | Ddim | Eb+ | E | Fm | **G** (G7) | **Ab** | Adim | Bb | Bdim |

Other keys move the same way: F# minor = KEY F#, SCALE MINOR. RICHNESS adds 7ths and 9ths as usual.

## MIDI MAP (HOME + LFO) and MIDI CHANNEL (HOME + EDIT)

- **MIDI MAP:** **STANDARD** (default), the chart below; **OFF**, notes only (controllers ignored).
- **MIDI CHANNEL:** **ALL** (default), or 1 to 16.

Both are shown on the screen and saved.

## The CC chart

STANDARD keeps to the numbers MIDI leaves free, plus three that mean the same on most synths (74 cutoff, 91 reverb,
93 chorus): a controller changes nothing by surprise. Set your controller's knobs to these numbers (most have an editor
app for it).

**Four knobs for everything:** set four knobs to **CC 16, 17, 18, 19**: they are K1-K4 of the page on the FM-1's
screen, so the page buttons choose what they change. **CC 15** picks the page
(0-12 MAIN, 13-25 FX, 26-38 CHORDS, 39-51 GROOVE, 52-64 BASS, 65-76 DECOR, 77-89 DRUMS, 90-102 SEQ, 103-115 MIXER, 116-127 DRUMS 2).

**Or one number per setting** (0-127 spans the whole range; a setting on another page shows on the screen):

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| MAIN (HOME) | 87 Sound | 20 Cutoff | 21 Glide | 22 Length |
| GROOVE 2 (HOME + ENV) | 23 Strum | | | |
| FX | 24 Delay | 25 Tremolo | 26 Chorus | 27 Reverb |
| CHORDS (SCL) | 28 Key | 29 Voicing | 30 Richness | 31 Scale |
| GROOVE (ENV) | 102 BPM | 103 Swing | 104 Density | 105 Sidechain |
| BASS (LFO) | 106 Sound | 107 Level | 108 Riff | 109 Filter |
| DRUMS (GLO) | 110 Pattern | 111 Kick | 52 Snare | 112 Hi-hat |
| DRUMS 2 (HOME + GLO) | 113 Rim | 53 Clap | 54 Tom | 55 Cowbell |
| DECOR (EDIT) | 114 Creature | 115 Eyes | 116 Backdrop | 117 Extra |

| Other | CC |
| --- | --- |
| Chord grid (SELECT) | 85 |
| Rhythm (ALGORITHM) | 86 |
| Sound (PRESET) | 87 |
| Scale (as 31) | 89 |
| Octave (-2 ... +2) | 90 |
| Strum (it left the CHORDS page for SCALE) | 118 |
| Cutoff / Reverb / Chorus (the usual numbers) | 74 / 91 / 93 |
| All Notes Off | 123 (or 120) |

Turning a drum up (111, 112, 113) while the drums are off switches them on. MIDI clock from the jack is followed like
USB's (the tempo and the beats).

## MIDI out over USB (HOME + ENV)

The FM-1 has no MIDI out jack: Blop sends MIDI over the USB-C cable, so a computer (a DAW, Ableton, Logic) or a USB-host
box such as a MIDI hub can record it or pass it on. Each part has its own channel, so a DAW can put them on separate
tracks:

| Channel | What |
| --- | --- |
| **1** | The chord (the four notes) |
| **2** | The bass |
| **3** | The synth groove (the chord's notes again at each rhythm hit) and the **arpeggiator** |
| **10** | The drums (General MIDI: kick 36, rim 37, snare 38, clap 39, closed hat 42, open hat 46, toms 45 / 48, cowbell 56) |

**HOME + ENV** steps through ten states, each press the next:

1. **WHOLE NOTES** (default): the chord and the bass root held, one note-on when the chord starts or changes
2. **WHOLE + BASS GROOVE**: the chord whole, the bass as its riff (a note on and off at each hit)
3. **WHOLE + ALL GROOVES**: also the synth groove on channel 3
4. **AS PLAYED**: every rhythm step, the strum included
5. **CLOCK ONLY**: no notes, only the clock, Start and Stop
6. to 9. **WHOLE** or **PLAYED** with the bass an octave up or down (so it does not sit on the drums in a recording)
10. **ONE CHANNEL**: everything on channel 1 with its pitches kept apart (bass from C0, drums from C1, the chord from C2 up)

With the arpeggiator on, its notes go out on channel 3; in the whole-notes states the chord stays whole on channel 1
underneath. The state is shown on the screen and saved.

## MIDI clock

- **In (USB or the jack):** Blop follows the tempo and the beats: the GROOVE page shows "SYNC"; the rhythms, the
  arpeggiator, the bass and the drums lock to them. When the clock stops, Blop goes on alone at the last tempo.
- **Out (USB):** 24 pulses per quarter note at the GROOVE page's BPM, a **Start** when the rhythm or loop begins and a
  **Stop** when it ends, so a second synth or a DAW can follow Blop. In "CLOCK ONLY" nothing else is sent.

## A MIDI foot controller (the jack; USB for CC 80 to 83 and program changes)

| Message | What |
| --- | --- |
| CC 80 (also 83, 64 to 67), value 64 or more | PLAY / STOP (a release does nothing) |
| CC 81 | The previous song that holds something (wraps) |
| CC 82 | The next song |
| Program change 0 to 11 | Song 1 to 12 (an empty one is said so) |
| CC 11 (expression pedal) | Master level, as CC 7 |

A song loaded from a pedal starts nothing: PLAY (or the pedal's PLAY) starts its loop. A CC or a program change that
nothing maps is shown on the screen (`MIDI IN  CC 14 = 127`), so you can see what your pedal sends.

## A second synth (a FMini-1) that follows the songs

Each song can carry a preset number for a second synth. **HOME + PRESET** picks it (0 to 199), **HOME + SELECT** jumps by
category, SAVE + a song key stores it. When a song loads, Blop sends over USB on channel 1: **CC 32** (bank: the number
divided by 100) and a **Program Change** (the rest), so a FMini-1 (bank x 100 + program = its preset slot) switches to
it. A song stored before v72 sends nothing. With PLAY = NOTES and MICRO on (SCALES.md), each note's cents also go out as a
**pitch bend** (+-2 semitones) on channel 1.

## Rhythms and the arpeggiator

CC 86 picks a rhythm of page 1 (the first 16); page 2 (the pads and more) is on the FM-1: HOME + ALGORITHM. The
arpeggiator has no CC numbers yet: set it on the ARP and ARP 2 pages (K1 to K4 are CC 16 to 19 while one of them is on
screen, and CC 15 does not reach them).

## Your own defaults: my_setup.h

A `my_setup.h` beside `app.c` (not in the repository) changes the first start and the reset (HOME + REC):

```c
#define BLOP_DEFAULT_MIDIMAP MAP_STANDARD   /* or MAP_OFF */
#define BLOP_DEFAULT_SCALE 0                /* 0 GRID, 1 MAJOR, 2 MINOR, 3 DORIAN, 4 MIXOLYDIAN, 5 HARM MINOR */
#define BLOP_DEFAULT_KEY 0                  /* 0 C .. 11 B */
#define BLOP_MIDI_OCTAVE 0                  /* -2 .. 2: octaves added to the notes from the jack */
#define BLOP_DEFAULT_MOUT 0                 /* the MIDI OUT state of the first start: 0 whole notes ... 9 (see HOME + ENV; the numbers are in app.c) */
```

A preset for a controller's own knob numbers is a name in `MAP_NAME` and a few lines in `CC_MAP` (app.c).

## Building on a Mac

`tools/build_mac.sh` builds the firmware in a Linux container (Docker Desktop running; the JieLi toolchain and the
AC79 SDK in `~/.jieli`, see the workflow). `tools/build_mac.sh NAME` also keeps the result in `versions/NAME/`.
