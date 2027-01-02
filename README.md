# GROOVE-36

A simple step sequencer for the R36S and other 640x480 handhelds: eight sample tracks, two synths, a noise channel, filters, LFOs, delay and reverb, glitches, dice, and an ambient mode that plays itself.

By Megalithic Enterprises: [megalithicenterprises.uk](https://megalithicenterprises.uk)

![The step grid](docs/grid.png)

| 303 settings | Dice |
|---|---|
| ![Sound screen](docs/sound.png) | ![Dice screen](docs/dice.png) |

| Glitch | Evolve and ambient | Break mode |
|---|---|---|
| ![Glitch screen](docs/glitch.png) | ![Evolve screen](docs/evolve.png) | ![A sliced break](docs/break.png) |

| The RAVE sounds and the arpeggiator |
|---|
| ![RAVE screen](docs/rave.png) |

**Early version.** Version 1 runs on an R36S. Glitch, Evolve, Ambient, Break mode, the RAVE sounds and the arpeggiator are newer and have only been tested on an emulated ARM processor so far.

## Install

1. Download [GROOVE-36-R36S.zip](https://github.com/Znidz/GROOVE-36/raw/main/download/GROOVE-36-R36S.zip) and unzip it.
2. Put the card in your computer and open the `roms/ports` folder.
3. Copy `GROOVE-36.sh` and the `groove36` folder into it.
4. Put the card back, refresh the games list, and open **Ports > GROOVE-36**.

If nothing happens, look in `groove36/log.txt`.

## Your own samples

Copy WAV files into `ports/groove36/samples`. Folders are fine, and each one shows up as a kit on the KITS screen. Loading a folder as a kit matches kick, snare, hat and so on by file name. 8, 16, 24 and 32 bit files work, mono or stereo, at any rate, up to a minute each. MP3 does not work: convert to WAV first.

## Buttons

| | |
|---|---|
| L1 / R1 | previous / next screen |
| START | play, stop (on the SONG screen: play the song from the cursor) |
| D-pad, A | move, set a step; hold A and press the D-pad to change what is under the cursor |
| B / X / Y | listen / step details, next preset or insert / mute or reset |
| hold L2 | pads: the D-pad and A B X Y play sounds |
| R2 | on GRID: record what you play on the pads |
| L2 / R2 | on SOUND and KITS: previous / next track |
| right stick | filter of this track: sideways cutoff, up and down resonance. Click to keep it |
| left stick | whole mix: sideways filter, up echo, down stutter |
| | while a stick is in use, the bottom of the screen shows which effect it is and how much |
| SELECT | help |
| SELECT + left/right, up/down | pattern, track |
| SELECT + A / B | copy / paste the pattern |
| SELECT + X / Y | random pattern / random sound for this track |
| SELECT + L2 / R2 | undo / clear the track |
| SELECT + L1 / R1 | slower / faster |
| SELECT + START, held | quit |

DISK has settings to swap A/B and X/Y and to choose what each stick does.

## The synth engines (SOUND, first knob)

- **ANALOG**: two oscillators, sub, pulse width, 12 or 24 dB filter.
- **SID**: Commodore 64 style: 12-bit waves, combined waves, ring modulation, sync, pulse sweeps, fast arpeggios, 6581 or 8580 flavour. An imitation written from the chip's published behaviour, not an emulator.
- **303**: acid bass with accent and slide. Accents are steps with velocity 115 or more.
- **BLEEP**: sweeps, hops, FM, warble, repeats and chaos. X rolls a new one.
- **RAVE**: an old sampler full of 1991. SOUND picks the crunchy piano, pluck, house organ, rave stab, orchestra hit, hoover, choir or dub siren. The Reese bass is a preset of ANALOG. All are made from scratch when the program starts, so nothing is sampled from a record. CHORD plays a whole chord from one step, and DOUBLE adds octaves.

## Arpeggiator

Every synth engine has one, in the ARP row of the SOUND screen. It turns one long step into a run of notes in time with the beat.

1. Set **ARP** to a chord. **IN KEY** and **IN KEY 7** always fit your song.
2. Set **ARP RATE** to 1/16, or anything else but CHIP.
3. On the GRID, place a step and make it long: hold A and press right. The run lasts as long as the step.

**ARP ORDER** has up, down, up-down, zigzag, rolling, pedal and random. **OCTAVES** makes it climb, **SWELL** lets it rise and sink over eight bars, and repeats on a step make it run faster. **CHIP** is the very fast C64 kind. The dice know about all of it: **SELECT + X** writes long steps for an arpeggio and riffs for chords.

## House templates

On the DISK screen, under START FROM, **NEW TUNE: HOUSE** and **NEW TUNE: LO-FI HOUSE** write an old-school house tune for you to build on. Key, chords, bass line, rhythm and sounds are different each time, so choose it again for another. Lo-fi is slower and swings more, with a quiet break under the beat, record crackle and an old sampler's grit.

Patterns 1 and 2 are the full groove with two different riffs, 3 is beat and bass, 4 the beat, 5 the chords, 6 a breakdown and 7 a fill. They are arranged on the SONG screen. Press **START** there to hear it all.

## Breaks

Break mode puts a whole drum loop on one track and cuts it into slices. Each step picks a slice, so you can play the loop straight, reorder it, roll it, or turn bits of it backwards.

1. On the KITS screen, pick a drum track, open **JUNGLE BREAKS** and load one. Break mode comes on by itself, and an empty track starts playing the loop.
2. On the GRID, press **A** to place a slice. Hold A: up and down choose the slice, left and right repeat it. **X** opens the details, with pitch and backwards.
3. **SELECT + X** re-chops the whole thing at random. Hold **L2** for slices on the pads.

It follows the tempo. On the SOUND screen, FIT set to **PITCH** speeds the loop up like a record, and **STRETCH** keeps its pitch. RUN ON decides whether the loop carries on until the next step or stops after one slice.

Your own loops work too. Put **BPM** and the tempo in the file name (`my break 165 BPM.wav`) and break mode comes on when you load it; otherwise switch BREAK on by hand, and set LOOP LEN if the speed is wrong. There are eight breaks included, all original.

## Glitch

Eight effects, one lane each: retrigger, tape stop, reverse, shuffle, stretch, gate, crush and filter. Put blocks on the 16 steps to switch them on. Blocks that overlap are combined, and every pattern has its own.

- **A** places or removes a block; hold A and press left or right to change its length
- **X** opens the settings of the lane, and the ones for all lanes
- **B** switches all glitches off and on, **Y** rolls new ones
- hold **L2** and hold any of the D-pad or A B X Y buttons to glitch live
- **APPLIES TO** picks drums only (the default), synths only, or everything
- **AUTO** drops in glitches by itself

## Evolve and ambient

**Evolve** changes the pattern a little at a time while it plays, and lets the sounds wander. Your original is not touched: **B** goes back to it, **X** keeps the version you hear. New notes stay in key, arpeggios and chords included. That is KEY and SCALE on the EFFECTS screen, or a key worked out from your own notes if SCALE is ALL or your notes do not fit it. The EVOLVE screen shows which key is in use. Tracks locked on the DICE screen are left alone. Changed steps have a green mark on the GRID screen.

**Ambient** makes slow music by itself, in the key set on EFFECTS. Pick a mood (Calm, Dark, Space, Rain, Machine, Pacific, Tapes, 8-Bit, New Age, Dub, Gamelan, Night Drive, Broadcast, Jungle Dawn, Deep Sea, Modular, Radiophonic or Dawn Tape), and press **Y** for a new piece. Drums are off unless you choose otherwise. There is a sleep timer, and SHIMMER and FREEZE for the reverb, which work on any song.

## Build

`./build.sh` makes the ARM program (needs `pip install ziglang` and `libsdl2-dev`). On a Linux PC: `gcc -O3 -ffast-math src/*.c src/x0x/*.c -o groove36 $(sdl2-config --cflags --libs) -lm`, then `./groove36 --window`.

| file | what it does |
|---|---|
| `src/engine.c` | makes all the sound |
| `src/glitch.c` | the glitch lanes |
| `src/evolve.c` | evolving patterns and ambient mode |
| `src/still.c`, `src/more.h`, `src/studio.h` | the moods from Pacific to Dawn Tape, shared with [Living Grid](https://github.com/Znidz/living-grid) |
| `src/oldskool.c` | the RAVE sounds. [X3 Wrapper](https://github.com/Znidz/X3-Wrapper) plays the same ones: keep this file the same in both |
| `src/dsp.h` | small sound building blocks they share |
| `src/song.c` | presets, demos, dice, files |
| `src/main.c` | screens and buttons |
| `src/x0x/` | the 303 voice, from ReplicantX0X |

Licence: GPL-3.0-or-later. See CREDITS.md.
