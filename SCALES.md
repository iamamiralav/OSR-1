# Blop: scales, including Middle Eastern scales with microtones

The SCALE setting (CHORDS page, K4; **HOME + SCL** switches between GRID and your last scale) has 17 scales after GRID:
MAJOR, MINOR, DORIAN, MIXOLYDIAN, HARM MINOR, LYDIAN, LOCRIAN, and from v74 **HIJAZ, HIJAZ 6TH, HITZASKIAR, USSAK,
BAYATI, SHUR, RAST, OUSAK, NAHAWAND, SABA**. With a scale chosen, the seven white keys play the scale's seven chords on the
song KEY, and the black keys the five notes outside it. The notes below are the scale on its key; "cents" are the
microtonal offsets from the written note (100 cents = one semitone, 50 = a quarter tone).

| Scale | Degrees (up) | Cents going up | Going down |
| --- | --- | --- | --- |
| HIJAZ | 1 b2 3 4 5 b6 b7 | b2 +12, 3 -12 | same |
| HIJAZ 6TH | 1 b2 3 4 5 6 b7 | b2 +12, 3 -12, 6 -50 | the 6th is the plain b6 |
| HITZASKIAR | 1 b2 3 4 5 b6 7 | b2 +12, 3 -15, b6 +12, 7 -15 | same |
| USSAK (Turkish, climbing) | 1 2 b3 4 5 6 b7 | 2 -23, 6 -23 | the 2nd drops to -68, the 6th is the plain b6 |
| BAYATI | 1 2 b3 4 5 b6 b7 | 2 -50 | same |
| SHUR (Persian) | 1 2 b3 4 5 b6 b7 | 2 -50 (koron) | the 5th is variable: -50 going down |
| RAST | 1 2 3 4 5 6 7 | 3 -50, 7 -50 | the 7th is the plain b7 |
| OUSAK (Greek, fretted) | 1 b2 b3 4 5 b6 b7 | none | same (Phrygian) |
| NAHAWAND | 1 2 b3 4 5 b6 7 | none | same |
| SABA | 1 2 b3 b4 5 b6 b7 | 2 -50 | same |

HIJAZ through OUSAK follow the published maqam and makam descriptions listed below. NAHAWAND and SABA are the common
Arabic forms and are not from the same source: check them with a teacher. The cents are averages: real intonation varies by
region and player, so tune by ear against recordings.

## The SCALE page (press SCL twice)

| Knob | What |
| --- | --- |
| K1 PLAY | **CHORDS** (the keys play chords) or **NOTES** (every key, black ones too, is the next note of the scale: key C4 is the key's note) |
| K2 MICRO | **OFF** (default): the scales play their written notes, standard tuning. **ON**: the cents above are tuned (chords, melody and arpeggio) |
| K3 DRONE | OFF, ROOT, ROOT+5 or ROOT+4: a held root, its octave and a fifth or fourth, following the song key |
| K4 DRONE LVL | The drone's level |

- **Going down:** in PLAY = NOTES, a key lower than the last one plays the scale's descending note; the arpeggiator uses the
  descending notes in DOWN, UP-DOWN and DOWN-UP (the right-hand column above).
- **Songs:** a song stores PLAY, MICRO, DRONE and its level (SAVE + hold a key); a song stored before v77 loads with
  chords, MICRO off and no drone. They are not saved between power-ons otherwise.
- **A second synth:** with PLAY = NOTES and MICRO ON, each note's cents also go out as a **pitch bend** on the chord
  channel (+-2 semitones range), so a synth set to +-2 plays the same quarter tones. Chords and the arpeggio send no
  bend (a synth has one bend for all its notes).
- **The MIDI notes** are whole notes: a microtone is the nearest note plus the bend.

## Sources

MaqamWorld (Jins Hijaz, Maqam Hijazkar, Maqam Bayati), Wikipedia (Ussak, Hicaz pitch class set, Turkish makam koma chart,
Rast, Dastgah-e Shur), Encyclopaedia Iranica (Shur), maqamlessons.com (Sami Abu Shumays), the Ableton maqam tuning guide.
