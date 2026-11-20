# What I added to Blop's sounds, drums and bass (v23 to v28)

## The 8 new ANALOG pads (PRESET knob, the 5th family)

None of these is a copy of a factory preset. Each one is built from the *technique* that tutorials and articles describe
for that kind of hardware. Names are descriptive on purpose.

| # | Pad | How it is built | Technique it follows |
| --- | --- | --- | --- |
| 33 | **PWM STRINGS** | A pulse wave whose width a slow LFO moves (0.55 Hz), a saw, a sub-octave pulse, slow swell, chorus at full | Juno-style: one oscillator with PWM, a sub, and the chorus doing the width |
| 34 | **SOFT BRASS** | Two detuned saws plus a third, a filter envelope that opens fast (1.4 octaves) and settles | Poly-synth brass pad |
| 35 | **LADDER PAD** | Three saws (one an octave down) into the 24 dB ladder filter with resonance and soft saturation, slow swell, gentle filter sweep | Moog-style: three oscillators, ladder filter |
| 36 | **LADDER SWEEP** | The same, with the resonance up (3.2) and the cutoff sweeping slowly (0.9 octaves, 0.12 Hz) | Resonant ladder sweep |
| 37 | **SUPER SAW** | Three saws, wide detune (34 cents), chorus at full | Detuned-saw stack |
| 38 | **WARM POLY** | Saw plus triangle, soft filter envelope, the ladder for warmth | Warm analog poly |
| 39 | **DARK DRONE** | A slow pulse, a saw an octave down, a sub, a very long swell (1.4 s) and release (3.5 s) | Dark, slow pad |
| 40 | **DREAM PAD** | Triangle plus a sine an octave up and a detuned third, very slow swell, chorus at full | Soft ambient pad |

(Their numbers on the PRESET knob are 33 to 40; the 32 older sounds are unchanged, byte for byte.)

### The engine tools I added for them
- **PWM**: a pulse wave whose width swings around 50% (a new wave type, band-limited).
- **A third oscillator** per voice (level, octave and detune), for a Moog's three or a sub.
- **A 24 dB ladder-style filter**: two filters in a row, the resonance on the second, behind a soft saturation.
- **Resonance per sound**, and a **filter LFO** (a slow cutoff sweep) so a pad is never static.

### Where the ideas come from
- Juno-style pads: [MusicRadar, "How to create an '80s Juno-style pad sound"](https://musicradar.com/how-to/how-to-create-an-80s-juno-style-pad-sound),
  [Attack Magazine, "Overmono-style pads with Roland Cloud Juno-106"](https://www.attackmagazine.com/technique/tutorials/overmono-style-pads-with-roland-cloud-juno-106/),
  [Bonedo, "Sound-Workshop: das Pad aus Team von Lorde"](https://www.bonedo.de/artikel/sound-workshop-pad-lorde-team):
  saw and pulse with slow PWM, a sub, a filter envelope, a little LFO on the filter, very slow attack and release,
  chorus doing most of the width.
- Moog-style: [Wikipedia, Memorymoog](https://en.wikipedia.org/wiki/Memorymoog),
  [Perfect Circuit, history of the Memorymoog](https://www.perfectcircuit.com/signal/moog-memorymoog-history),
  [Reverb, a guide to synth filter types](https://applink.reverb.com/news/a-guide-to-synth-filter-types-ladders-steiner-parkers-and-more):
  three oscillators per voice, a 24 dB ladder low-pass that can be pushed to resonate.
- **Honest limits of the research:** the searches did not return specific Moog pad settings, and nothing on the
  Jupiter-8. The values in the table (times, detune amounts, resonance) are my own tuning of those general techniques,
  checked by measurement (loudness matched to SYRUP within about 1.5 dB, no clipping), not by ear.

## The new drum voices (DRUMS 2 page: HOME + GLO; MIDI CC 52 to 55)

| Voice | How it is made | Technique |
| --- | --- | --- |
| **SNARE** | Two sine tones (dropping a little in pitch) plus high-passed noise | 909-style: a tuned tone plus noise |
| **CLAP** | Band-passed noise: three short bursts 9 ms apart, then a tail | The hand-clap circuits of the classic machines |
| **TOM** | A sine that drops in pitch from high to low; an accent (X) a fourth higher | Analog tom |
| **COWBELL** | Two square waves, 540 Hz and 800 Hz, softened | 808-style cowbell |
| **808 KICK** | The existing kick with a long body and a slow pitch drop (in TRAP, 808 BOUNCE, DRILL, HALF STEP) | Long sine kick |

Sources: [Wikipedia, TR-808](https://en.wikipedia.org/wiki/Roland_TR-808),
[Wikipedia, TR-909](https://en.wikipedia.org/wiki/Roland_TR-909),
[Sonic State, "Synthesizing an 808 drum kit"](https://sonicstate.com/amped/2021/03/16/synthesizing-a-tr-808-drum-kit),
[Sound On Sound, "Practical snare drum synthesis"](https://www.soundonsound.com/techniques/practical-snare-drum-synthesis).
(The research did not give the cowbell's circuit in detail; its two frequencies are the commonly quoted 808 ones.)

Levels: SNARE, CLAP, TOM and COWBELL each have their own level (K1 to K4 of DRUMS 2), all under the master DRUMS level
on the MIXER. I matched them to your kick and rim: their peaks are within about 3 dB.

## The 30 drum patterns (DRUMS page K1)

Original 10: KICK ONLY, HOUSE, TECHNO, MINIMAL, 2-STEP, BREAK, HALF-TIME, ELECTRO, DUB, BOSSA.

New 20: BOOM BAP, TRAP, REGGAE, DISCO, FUNK, 808 BOUNCE, BREAKBEAT, TRIBAL, ROCK, HALF STEP, AFRO, SON CLAVE, SAMBA,
DRILL, ELECTRO FUNK, INDUSTRIAL, LO-FI, AMBIENT, JAZZ, TRANCE. Generic grooves of those styles, 16 steps each.
Drums only play while a rhythm is running (not with rhythm HELD), as before.

## Chord-change glitch: what was checked (v24)

- The dip when changing chord with GLIDE OFF (a fade to silence then a new attack, about 10 ms) is fixed: the new chord
  switches at once and keeps the level.
- Audit: all 40 sounds, with glide off and on, rhythm and held chord, each change compared with a no-change run: no
  remaining dip (the two cases that first looked like one, DAWN and SOFT METAL, were 99% and 95% with a longer window).
- Not tested by ear. Not covered: a brief interruption when the FM-1 writes to its memory (saving songs and settings),
  which the dropout counter (HOME + OCT+) may show.

## Random silent steps in a rhythm

The engine log of every step (15 rhythms, 20 bars each): with DENSITY at its default (0), 4,875 steps, 0 skipped, 0 dropped.
With DENSITY at 30, about 26% of hits are dropped at random, in every rhythm. DENSITY is on the GROOVE page (ENV button), K3,
and shows 0 when centered; below it, "fewer hits" is its job.

## The bass (v27): 11 new sounds and 16 new patterns (BASS page: K1 sound, K3 riff)

Blop had 7 bass sounds (OFF, SUB, ROUND, ACID, REESE, PLUCK, FM) and 8 patterns. They are unchanged: I rendered all 48
combinations of the old sounds and patterns with the old and the new engine, and the audio is byte for byte the same.

### New bass sounds

| Bass | How it is built | What the sources say |
| --- | --- | --- |
| **MOOG** | Three saws an octave apart (outer two slightly detuned), 24 dB ladder filter, moderate resonance | Minimoog bass: three oscillators an octave apart, low-pass only, the filter does the character |
| **FUNK** | Square plus saw plus a sub, a snappy filter, short body | Funk and "Thriller"-style Minimoog basses: sharp filter envelope |
| **JUNO SUB** | Pulse, saw and a sub sine, a soft filter | Roland's own guide: the Juno's architecture suits thick analog bass |
| **808 SUB** | A saturated sine with a long decay | Trap and hip-hop sub bass (not researched, my own knowledge) |
| **HOUSE PLUCK** | Saw plus square, a resonant, short pluck | House basses are often plucked sounds that give the bounce |
| **ACID SQUARE** | A single square wave, high resonance, short filter decay | The 303 has one oscillator, saw or square; resonance is the key |
| **ACID 24** | A saw into two filters in a row (24 dB), resonant, driven | Guides suggest two low-pass filters with heavy envelope and resonance |
| **DX BASS** | FM: the modulator at the note's pitch with a little feedback, its depth falling fast | The DX bass: a modulator whose level falls quickly acts like a filter sweep; feedback adds punch |
| **FM TECHNO** | FM with the modulator an octave up (ratio 2) | "Modulator ratio 2 gives the classic techno bass; 4 goes into rave" |
| **REESE DEEP** | Three saws detuned by plus and minus 0.3 semitone, steep 24 dB filter, drive | Reese: detuned saws (about 0.3 semitone), steep low-pass, phasing from the detune |
| **WOBBLE** | Saws and a sub, the filter swung in eighth notes (2.2 octaves) | Only the general idea (an LFO on the cutoff) is in the sources; the dubstep wobble itself is my own knowledge |

New engine tools: a bass table of recipes, a second filter stage (24 dB), soft saturation, FM, the tempo-synced filter
wobble. Patterns can now also use the **fifth** (5) and the **flat seventh** (7) above the root, and an **accent** (X): louder
(measured +2.1 dB) with a deeper filter sweep, like a 303's accent. (The 303's slide is not implemented.)

### New bass patterns (16 steps; x note, X accent, o octave, 5 fifth, 7 flat seventh, - tie, . rest)

| Pattern | Steps | Idea |
| --- | --- | --- |
| DISCO | `xoxoxoxoxoxoxoxo` | Alternating octaves (the best-supported pattern in the sources) |
| PULSE 8THS | `x.x.x.x.x.x.x.x.` | Pulsing eighths |
| HOUSE OFFBEAT | `..x...x...x...x.` | Short notes between the kicks |
| TECHNO ROLL | `.xxx.xxx.xxx.xxx` | Rolling sixteenths that leave the kick's beat |
| REGGAE | `x-----5---x-5---` | Root and fifth, long notes (the sources describe root-fifth reggae figures) |
| DUB | `x-----..x-----5-` | Sparse |
| FUNK | `x..x..x...x.7x.x` | Syncopated, with a flat seventh |
| SLAP | `X..x.xo.x..xX.o.` | Accents and octaves |
| WALKING | `x---5---o---5---` | Root, fifth, octave, fifth (a simple version) |
| ACID A, ACID B | `X.xox.xX.o.x.xo.`, `x.xxox.xX.x.o.xX` | Accents and octave jumps (the 303 advice: notes that fit the track, then random octaves and accents) |
| TRANCE | `xxoxxxoxxxoxxxox` | Sixteenths with octaves |
| 808 TRAP | `X-----x---x-----` | Long sub hits |
| SYNTHWAVE | `XxxxXxxxXxxxXxxx` | Accented sixteenths |
| BOSSA | `x--.5--.x--.5-..` | Root and fifth |
| DNB | `x-----.x..x-----` | Two-step |

**Honest limits.** The sources are tutorials and articles about the techniques; none gave exact patch values for
hardware, and the numbers I used are my own tuning (balanced for loudness against your ROUND bass, checked for pitch,
accent, wobble rate and FM brightness on rendered audio, not by ear). The walking-bass figure, the funk and slap figures and
the trance, synthwave, bossa and DNB patterns are my own simple versions: the searches did not give those patterns.

### Sources
- Overview and classics: [Lunacy, essential synth bass sounds](https://lunacy.audio/synth-bass/),
  [MusicRadar, 4 legendary bass synths](https://www.musicradar.com/how-to/4-legendary-bass-synths-find-out-how-they-work-and-get-their-sound),
  [Emastered, synth bass guide](https://emastered.com/blog/synth-bass)
- Moog and funk: [MusicRadar, a Minimoog-style bass patch](https://musicradar.com/how-to/minimoog-analogue-bass),
  [MusicRadar, the Thriller bass](https://www.musicradar.com/how-to/recreate-thriller-synth-minimoog)
- Acid: [MusicRadar, an acid bassline](https://www.musicradar.com/how-to/make-acid-bassline-fatboy-slim-303),
  [Attack Magazine, an acid house bassline](https://www.attackmagazine.com/technique/tutorials/how-to-make-an-acid-house-bassline/),
  [MusicRadar, the TB-303 guide](https://www.musicradar.com/news/producers-guide-roland-tb-303)
- Reese: [Native Instruments, Reese bass](https://blog.native-instruments.com/reese-bass/),
  [MusicRadar, an old-school Reese](https://musicradar.com/how-to/how-to-create-a-classic-old-school-reese-bass-sound)
- FM: [MusicTech, advanced FM synthesis with Dexed](https://musictech.com/tutorials/learn-advanced-fm-synthesis-with-dexed/)
- Juno and house: [Roland, creating Juno basses](https://articles.roland.com/?p=64263),
  [MusicRadar, classic house bass sounds](https://www.musicradar.com/news/5-house-bass-sounds)
- Patterns: [Attack Magazine, eight common bassline styles](https://www.attackmagazine.com/technique/tutorials/low-end-theory-exploring-eight-common-bassline-styles/),
  [Splice, basslines for different genres](https://splice.com/blog/how-to-make-basslines/)

### Measured on the FM-1 (v27)
Worst case I could build (DARK DRONE pad, REESE DEEP bass with the TRANCE pattern, drums, every effect at max, 2 minutes):
CPU 75 to 76%, no dropouts during the run. Heavy basses one by one, with the same load: 56 to 61%. The idle level depends on
what is switched on in the setup (an A/B install of v26 and v27 gave the same idle level).


## Post-punk and dark wave (v28)

**Why the snare seemed to play when kick, hi-hat and rim were off:** the snare has its own level. It was on the hidden DRUMS 2 page
(default 70%), so nothing on the DRUMS page turned it down. Now every voice has its own knob: DRUMS = PATTERN, KICK, SNARE, HI-HAT;
DRUMS 2 (HOME + GLO) = RIM, CLAP, TOM, COWBELL. The MIXER page (ARP button) has DRUMS, the master over all of them.

### 10 new drum patterns (30 to 39)
POST PUNK, MECHANICAL, TOM TRIBE, TOM DRIVE, MOTORIK, GOTH MACHINE, SLOW TOMS, COLD WAVE, NEW WAVE, DUB WAVE. 16 steps each.

### 3 bass sounds and 5 patterns
Sounds: HOOK BASS (bright, high on the neck, chorus-like), PICKED (plucked, clicky), DARK PULSE (dark filtered pulse).
Patterns: POST PUNK, HOOK A, HOOK B, LEGATO 8THS, GOTH RUN.

### 8 DARK WAVE pads (6th family of PRESET)
COLD STRINGS, BLACK CHOIR, ICE PAD, FARFISA, SCREAM PAD, NIGHT DRIFT, GHOST ORGAN, STATIC WALL.
Levels were measured and balanced against the other pads.

### Sources and honest limits
Researched: style descriptions of post-punk and dark wave drumming, Peter Hook-style high bass, string-machine (Solina) pads,
cold wave and Sisters of Mercy drum-machine style (BeatKey, Far Out, Reverb and Guitar World on Peter Hook, MusicRadar on the Solina,
Wikipedia on cold wave and The Sisters of Mercy). These give descriptions, not note-by-note patterns.
My own: the exact patterns and pad tunings are my interpretation. FARFISA was not covered by the research. I cannot judge sound by ear.
Not possible: 3/4 and 6/8 feels, because the grid is a fixed 16 steps.

### Measured on the FM-1 (v28)
DARK WAVE pads (STATIC WALL, NIGHT DRIFT) with DARK PULSE bass, POST PUNK drums, every effect at max: CPU 58 to 66%, peak 66%,
0 dropouts, also over 60 seconds of playing. Your setup was stored in song 12 first and loaded back afterwards.


## More drums, kits, bass and riffs (v34)

**Drum KIT (DRUMS 2, K4).** One kit for every pattern: 808, 909, ACOUSTIC, LO-FI, INDUSTRIAL, GATED 80S, TIGHT, SOFT, TRIBAL,
BIG ROOM. PATTERN'S OWN (the first) keeps each pattern's own kit as before. A kit sets the kick's pitch drop and body, the hi-hat's
tone and decay, the rim, the snare's tone, noise and decay, the clap tail, the tom's pitch and decay. The numbers are my own tuning
of this engine's voices, aimed at the style in the name; they are not recordings or measurements of those machines.
The cowbell level knob made room for it: the level stays where it was saved, and a pattern's cowbell still plays.

**20 new drum patterns (40 to 59):** REGGAETON, DNB, JUNGLE, FOOTWORK, DUBSTEP, LAID BACK, CUMBIA, AFROBEAT, BOOGIE, ELECTRO BREAK,
NEW JACK, GABBER, PSY TRANCE, TECHNO TOMS, DEEP HOUSE, AFRO HOUSE, AMEN BREAK, SKA, BALLAD, MARCH. 16 steps each. They are my
own sketches of those grooves from general knowledge (for example the dembow's kick on every beat with the snare hits on the
"and" of the second and fourth beats); I did not check them note by note against sources.

**9 new bass sounds:** ORGAN BASS, UPRIGHT, SUPER SAW BASS, CLAV BASS, ELECTRO BASS, GROWL, DEEP SUB, ARP BASS, FM SLAP.
Built from the same oscillator, filter and FM parts as the other table basses (see v27). Their levels were measured one by one in the
simulator and set to the median of the older bass sounds (within 0.2 dB).

**16 new bass riffs:** MOTOWN, BLUES WALK, SKA WALK, DEMBOW, HALF STEP, GARAGE, AFROBEAT, ARP UP, PEDAL, BOOM BAP, ROOTS, TUMBAO,
BOSSA 2, ELECTRO, STADIUM, SYNC 16. The same 16-step notation as before (x note, X accent, o octave, 5 fifth, 7 flat seventh,
- tie, . rest). They are only root, fifth, octave and flat-seventh patterns: no chromatic walking lines.

**Not judged by ear.** I can measure level and check the patterns' notes, not how they sound.

### Measured on the FM-1 (v34)
GROWL, SUPER SAW BASS and DEEP SUB basses with the BIG ROOM kit, a drum pattern, every effect at max, 30 s: CPU 50 to 58 %,
no dropouts. (The effects no longer run on the bass since v33, which keeps the load lower than in v27.)


## FX 2: rotary, chorus, plate, hall (v36)

HOME + FX opens the second effects page. All four act on the synth only (the bass and the drums stay dry), like the first page.

| Knob | What it is | How it is made |
| --- | --- | --- |
| ROTARY | A rotary-speaker (Leslie-style) effect. 0 = off; more = faster rotors (about 0.8 to 6.7 Hz) | The sound is split at about 700 Hz. The high part (horn) is delayed up to 0.8 ms and made louder and softer as it turns (doppler and amplitude), the low part (drum) only gets a shallow amplitude movement. Two microphones a quarter turn apart give the stereo. The speed rises and falls slowly, like real rotors. |
| CHORUS | A second chorus, slower and wider than JUNO | Two delays of about 16 and 22 ms, each moved slowly (0.37 and 0.53 Hz), one to each side. |
| PLATE | A bright reverb, about 2 s | A 4-line feedback network (the same design as CLOUD), short lines, little damping, no pre-delay. |
| HALL | A medium hall, about 2.8 s | The same network with longer lines, more damping and a 22 ms pre-delay. |

**Honest limits.** These are my own simple designs from the general description of these effects; I did no new research for them, and
I cannot judge how they sound. The rotary has one speed knob, not a slow/fast switch with its own acceleration. PLATE and HALL have fixed
decay times. The page-1 JUNO is also a chorus and CLOUD is also a hall; page 2 adds different ones.

**Cost.** With all four at 0 nothing is computed and the sound is byte for byte the same as v35 (checked by rendering both and comparing).
Everything on both pages at max, with drums and a heavy bass: CPU 64 to 65 % on the FM-1, no dropouts in 30 s (about 15 points more than without page 2).
