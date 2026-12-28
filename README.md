# SPIRALED

A monophonic synth firmware for the M-VAVE FM-1 by **blisterpop** (Jimmy Lem). It began as a fork of
[MONSUN](https://github.com/swtdr34mz-afk/MONSUN) by swtdr34mz and has grown its own shape: Jimmy's **Spiral** voice
(his Max for Live synth from February 2025) in place of the oscillators; four filters to switch between (LADD, MS,
VARI, DIODE), each with its own CHARACTER page; two envelopes and three modulators that can be sent anywhere, including
into each other; and a wandering LFO with jitter and smoothing. MONSUN's effects and screens are still at its heart.
Built on [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp).

New to synths? Start with the [quick start](QUICK_START.md), or [play it directly in the browser](https://blisterpop.github.io/Spiraled/emu/).

Unofficial, and a work in progress: no sequencer, no drum machine, made to be played from the keys or driven over MIDI.

## The voice

Spiral, as in the Max device (v0.4): three raw saws at the note (no band-limiting, the grit is wanted), one of them
multiplied by a **logarithmic spiral**, cos(2πx)·e^(2x) (one coordinate of a spiral whose radius grows about 7.4 times
per turn), and the result run through a biquad filter whose own
coefficients are driven by audio. Then a hard clip, and from there into the filter.

| Knob | What it does |
| --- | --- |
| **BLEND** | The plain saw against the saw times the spiral |
| **JUICE** | An offset into the filter and how hard saw 2 drives it (0 .. 0.75) |
| **SPIN** | The spiral's speed, 0 .. 1000 Hz |
| **WARP** | The sine that sets the filter's first coefficient, 4 .. 100 Hz (its phase pushed by saw 2) |

BODY holds what is added to the Spiral, after its clip and before the filter:

| Knob | What it does |
| --- | --- |
| **DETUNE** | Two more copies of saw 2 (inside the Spiral it only drives JUICE and the filter FM), one sharp, one flat: up to 50 cents each way over three quarters of the knob, then opening to an octave up and an octave down; at 0 they come back into step |
| **BALANCE** | Left only the Spiral (SPIRAL), right only the two copies (WAVES) |
| **SUB** | An octave down: right a sine, left a square |
| **NOISE** | Right hiss (rolled off from about 3 kHz), left steps: 8 random steps per cycle of the note, so it follows the pitch. Gentle over the first half; at full about 8 dB under the Spiral |

STACK shapes those two copies of saw 2 (hear them with BALANCE or RING up):

| Knob | What it does |
| --- | --- |
| **SHAPE** | Saw at the left, square in the middle, triangle at the right, smooth in between |
| **WIDTH** | Moves the wave's middle: the square becomes a pulse, 50 % down to 5 % wide, the triangle leans toward a saw, the saw bends. A modulator on WIDTH gives PWM |
| **RING** | Off at the left; to the right the Spiral multiplied by the copies takes over, at the far right alone. Works with BALANCE at SPIRAL too; metallic in the last quarter of DETUNE |
| **SYNC** | Off at the left; to the right the copies run up to 3 octaves above the note and restart with each of its cycles (hard sync). DETUNE then sets the two copies' sweeps apart, without beating |

The idea came from the logarithmic spiral itself, which Jimmy was reading about while building the Max device in
February 2025.

JUICE and WARP are narrower than on the Max device (0 .. 5, 0 .. 100 Hz), to where they sound best. The defaults
are the knobs in Jimmy's `Spiral-A` Live set (59 %, 685 Hz, 71 Hz), with JUICE at 0.25. **VCO LVL** sets how hard the
clipped Spiral drives the filter.

## The filters

**FILTER**, K1 on the FILTER page, picks the filter (CC 113). **HOME** opens
the **CHARACTER** page, whose knobs follow the filter (the page it starts on). All four run at twice the sample rate and
track the keys; CUTOFF, RESON, the filter EG and the modulators work the same on each. The three new ones were written
for SPIRALED from Vadim Zavalishin's *The Art of VA Filter Design* (zero-delay feedback); no code was copied.

| Filter | What it is | CHARACTER: K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- |
| **LADD** | MONSUN's 24 dB ladder low-pass (after Antti Huovilainen): four saturating stages; self-oscillates | DRIVE | SLOPE (24 .. 12 dB) | BASS | COLOR |
| **MS** | MS-20 style: a 12 dB low-pass whose resonance runs through a clipping feedback path, so it screams near the top; it takes HP CUT / HP RES as its own resonant high-pass in front (which screams too; set them on FILTER 2) | DRIVE | WIDTH | BITE | COLOR |
| **VARI** | A clean 12 dB state-variable filter; never self-oscillates | DRIVE | MORPH (LP, BP, HP) | BASS | COLOR |
| **DIODE** | A diode ladder, TB-303 style: four stages that load each other, a soft slope and a rounder resonance | DRIVE | BASS | ASYM | COLOR |

**DRIVE** pushes the filter's input (x0.2 .. x5.6, x1 in the middle); below x1 it is cleaner, above rougher, at about
the same level. **BASS** gives back the low end that resonance takes away. **BITE** makes the MS's clipping harder
and lopsided. **WIDTH** (MS) brings its high-pass up underneath CUTOFF, from 5 octaves below to right on it (0 at the left: OFF),
and keeps it there: the knob, envelopes and LFOs then sweep both as one band, narrower to the right. HP RES (FILTER 2) makes
its lower edge scream too; if HP CUT is higher, HP CUT wins. **ASYM** (DIODE) pushes one half of the wave up before the filter (even harmonics; at full, a
half-wave rectifier). **COLOR** tilts the top end after the filter, with two wide bands (about two octaves each) at 2 kHz and 4 kHz:
right raises 4 kHz (up to +8 dB) and lowers 2 kHz by as much, left does the reverse, the middle is flat (FLAT,
switched off). The screen shows what 4 kHz gets. The defaults leave the LADD exactly as it was.

## Envelopes and the rest

Two ADSRs: **EG1 (FILT)** moves the cutoff (by EG LEVEL) and **EG2 (AMP)** opens and closes the volume; **EG1 TIME**
and **EG2 TIME** (ENV SHAPE, the last ENV page) scale a whole envelope, up to 10 times slower or 6 times faster. The same page
has two knobs for both envelopes at once: **CURVE** bends the attack (middle: a straight line; right: fast, then easing in; left: a
swell, which at the far left waits for about two thirds of the ATTACK before it rises), and **JITT** makes each note, and
each pass of LOOP, a little different in time and height (up to an octave faster or slower, down to half as high). Each also has its own
**DEST** page (ENV steps through EG1, EG1 DEST, EG2, EG2 DEST, ENV SHAPE) with a level to each of the 35 destinations, like the
modulators: EG1 can push BLEND as it sweeps the filter, EG2 can speed up MOD1 with every note. Glide (always, or AUTO: only legato), legato, VCF FFM,
velocity to cutoff and level.

If the FM-1 runs short of time (the load over 88 % for a second), it drops the filter's oversampling by itself and
shows **ECO**.

## The modulators

Three, MOD1 to MOD3 (and EG1, EG2 on their own DEST pages): each has one source, and its own level to each of 35
destinations at once, listed in the order the sound travels: the voice (PITCH, OSC, WAVE, COLOR, DETUNE, BALANCE, SUB,
NOISE, SHAPE, WIDTH, RING, SYNC), the filter (CUTOFF, RESO, F FM, EG LEVEL, HP CUT), VCA and the envelopes (EG1 TIME, EG2 TIME), the effects (D GAIN,
D LVL, D MIX, MFX FD, MFX SP, MFX MX, T FEED, T DRIFT, T MIX) and the modulators themselves (MOD1 to MOD3, RATE and LVL). On a
DEST page **DEST** (K1) scrolls the list (eight rows show; a thin bar on the right shows where you are) and **LVL** (K2)
sets the level; under the DEST knob the full name shows. EG1/EG2 TIME make that envelope's times up to 8x longer (+) or
shorter (-). D MIX, MFX MX and T MIX move that effect's MIX. D LVL moves DIRT's LVL knob, whatever it is in that type: SPLIT,
GEIGER's SHAPE, BIT CRUSH's BITS, the level on the others (the DEST knob says which).
WAVE moves BLEND. PITCH moves the whole pitch (the filter's key tracking follows); OSC only the Spiral's (the filter
stays). COLOR moves COLOR by up to ±8 dB, on top of the knob (not on MS). Pitch levels are fine around zero and reach ±24 semitones. A modulator's **RATE** destination speeds
it up or slows it down by up to 4 octaves (ENV, FOLLOW: their times); its **LVL** destination turns its output from nothing to
double. So one modulator can move another's speed or depth, or its own.

| Mode | K2 | K3 | K4 |
| --- | --- | --- | --- |
| LFO | RATE | WAVE: TRI, SQUARE, PULSE 25, TRAPEZ, CHAOS SAW, WNDR | FADE (+ in, - out, far left: one cycle) |
| ENV | A | D/R | S |
| RANDOM | RATE | LAG | PROB |
| STEP | # (1..16 steps) | STEP | ->LVL |
| FOLLOW | ATT | REL | GAIN (+0 .. +24 dB) |

**FOLLOW** is an envelope follower: it follows the voice's level after the filter and amp (before DIRT, MOD and TIME),
0 to 1 like ENV, so it moves with your playing, the envelopes, filter sweeps and resonance. ATT and REL share ENV's A
and D/R (the same times), GAIN shares S; a RATE destination on it scales ATT and REL. On its DEST page, K3 (SYNC,
which FOLLOW has no use for) is **THRESH**: OFF, then -60 .. 0 dB; below it FOLLOW stays at 0, above it the rest
opens back up to the full 0 .. 1.

**WNDR** is a slow random wander: each cycle it glides (never jumps) most of the way to a new random point.

Their second page: **DEST** (choose a destination; past HPF the list turns to the MOD panel), **LVL** (its level),
**SYNC** (FREE, KEY, BPM, BPM KEY), and **JITT/SMTH**: left of the middle adds jitter (random jumps, about 12 per
cycle), right of the middle smooths the output (a lag up to 2 s), the middle does neither. In STEP mode K4 is **RATE**
instead. With SYNC on FREE, the rates run 0.02 .. 50 Hz; on BPM, they are note lengths from **16 BARS** to
**1/128**. The step modulator starts over with each note you play.

## Tempo

From incoming **MIDI clock** whenever it arrives (half a second without it, and the tempo is its own again), otherwise
**TEMPO** on the GLOBAL page, saved with each preset. It sets the synced modulators and the delay. MIDI START / STOP do
nothing: there is nothing to start.

## The effects

A 2-pole **high-pass** (HP CUT on the filter page; with the MS it moves inside the filter), then

- **The order** of DIRT, MOD and TIME is yours, and saved with the sound: on the DIRT, MOD or TIME page press **FX** to pick
  that effect up (its block lifts on the screen), turn **SELECT** to move it along the chain, press **FX** again to put it
  down (any other button puts it down too). On the FX pages **ALGORITHM** moves along the chain as it is on the screen, then
  to FX MORE; the dots follow the chain's order. FX or ALGORITHM from any other page opens the first effect in the chain. The DEST pages follow
  each effect wherever it goes. With DIRT after MOD or TIME it runs on both sides (a little more CPU).
- **DIRT** GAIN, LVL, MIX; nine types:
  - HARD CLIP: round at low GAIN, square at the top
  - FOLDBACK: sharp folds, lopsided as GAIN rises
  - S-CURVE: soft, with the lows lifted a little first, like a warm preamp
  - TRI CLIP: round folds, like a sine, with a +6 dB peak after them that rises with GAIN (300 Hz .. 3 kHz)
  - SHRED: rectified and folded; an octave up comes in at high GAIN; softened above about 5 kHz
  - FUZZ: lopsided and starved: as a note dies away it sputters and gates
  - SPLIT: the lows stay clean, only the top folds; LVL is SPLIT, where it splits (100 Hz .. 2 kHz)
  - GEIGER: read through a shape that GAIN (x1 .. x16) folds back and forth through; LVL is SHAPE (CHEBY, CHEBY 5, STAIRS, SAW,
    PULSE, RECT, RANDOM, HOLES; between two it blends); softened above about 3 kHz
  - BIT CRUSH: GAIN is RATE (held 1 .. 32 samples, smoothly); LVL is BITS: middle CLEAN, left RAW, right FILT (a filter
    after it, darker the further right), down to 2 bits at either end
- **MOD** CHORUS, ENSEMBLE, FLANGER, TREMOLO, VIBRATO: DEPTH, SPD (0.01 to 20 Hz), MIX; WIDTH and FEED on FX MORE. Some knobs do two things:
  - DEPTH: on TREMOLO deeper up to the middle, from there choppier; on VIBRATO deeper, and from the middle on unsteady too.
  - WIDTH: the stereo spread; on TREMOLO it sets left against right (full: auto-pan; 0: both together).
  - FEED: feedback, and **lo-fi** on a slower curve: left of the middle worn (dull, wavering), right of it crushed (low sample
    rate, few bits). In the middle clean. TREMOLO and VIBRATO have no feedback: there the knob is MFX LF.
- **TIME** DELAY (left and right times), TAPE, PING PONG, LARGE REV, SOFT REV (PRE, SIZE; SOFT is darker and shorter, up to about 3 s, LARGE up to about 6 s): MIX; FEED and DAMP (- low-pass,
  + high-pass) on FX MORE. Delay times are free or in tempo (DLY SYNC: 1/2 .. 1/128), up to 1 s.
  - **TAPE** is mono, dark and a little noisy, with wow, flutter and saturation built in. Its times go further: 1/128 to 8 BARS with
    dotted (D) and triplet (T) ones, or 10 ms to 16 s free; right is longer in both. The tape holds 24 s: a time that doesn't fit at
    a slow tempo plays (and shows) as the next shorter one (8 BARS fits from about 81 BPM). FEED near its end feeds itself.

**FREEZE** (PLAY) holds what is in TIME for good, on every type (changing TYPE lets it go, except between DELAY and PING PONG). A frozen delay is a loop, and its pitch can be moved, speed
and pitch together. By hand:

- **DELAY**: while frozen, TIME L and TIME R become PITCH L and PITCH R, in half semitones from where it was caught (0, the
  middle): right is up, left is down, 32 semitones either way. TIME itself stays as it was.
- **TAPE**, **PING PONG**: the same with their one TIME, and a **DRFT** knob (K3), frozen or not, that needs no modulator. On PING
  PONG it is a slow random wander of the pitch, OFF up to 200 cents either way. On TAPE it is the state of the machine, 0 steady to
  100 worn out: wow, flutter and wander.

Let go, what was held fades with the amp envelope's **RELEASE** (EG2), the delays' loop at the pitch it had; the delay itself
starts afresh beside it. On the reverbs the tail fades at that rate, or sooner if FEED is low.

By modulation: **all the TIME effects** have **DRFT** as a destination on the MOD1, MOD2, MOD3, EG1 and EG2 DEST pages. On DELAY, TAPE and
PING PONG it bends the pitch, frozen or not, up to +-24 semitones (on TAPE and PING PONG it adds to the DRFT knob); on the reverbs it makes
the tail drift (LARGE REV: left and right against each other; SOFT REV: together). The reverbs have no knob for it. Nothing
moves on the TIME page while DRFT is modulated: it is seen on the DEST pages.

## Pages

| Button | Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- |
| HOME | **CHARACTER** | DRIVE | (by filter) | (by filter) | (by filter) |
| HOME again | **VOICE** | BLEND | JUICE | SPIN | WARP |
| HOME a third time | **BODY** | DETUNE | BALANCE | SUB (middle off; right a sine, left a square, an octave down) | NOISE (middle off; right white, left steps) |
| HOME a fourth time | **STACK** | SHAPE | WIDTH | RING | SYNC |
| SEL | **FILTER** | FILTER (LADD, MS, VARI, DIODE) | CUTOFF | RESON | EG LEVEL |
| SEL again | **FILTER 2** | HP CUT | HP RES | | |
| ENV | **EG1 (FILT)**, **EG2 (AMP)** | ATTACK | DECAY | SUSTAIN | RELEASE |
| ENV (after each EG) | **EG1 (FILT) DEST**, **EG2 (AMP) DEST** | DEST | LVL | LOOP (OFF, 50 ms .. 8 s: the EG starts again while the key is held) | VEL (how much velocity scales it as a source; MIDI too) |
| ENV, the last | **ENV SHAPE** | EG1 TIME | EG2 TIME | CURVE | JITT |
| LFO | **MOD1**, **MOD1 DEST**, **MOD2**, **MOD2 DEST**, **MOD3**, **MOD3 DEST** | MODE / DEST | (by mode) / LVL | (by mode) / SYNC (FOLLOW: THRESH) | (by mode) / JITT/SMTH (STEP: RATE) |
| EDIT | **SET** | GLIDE | VCO LVL | VCF TRACK | VCF FFM |
| EDIT again | **SET 2** | VCA LVL | LEGATO | GLIDE MODE | |
| FX, then ALGORITHM | **DIRT**, **MOD**, **TIME** (in the chain's order), **FX MORE** | TYPE | | | MIX |
| GLO (tap) | **GLOBAL** | TEMPO | VEL>CUT | VEL>VCA | DLY SYNC |
| GLO again | **SETTINGS** | BEND (semitones) | MIDI CH | VELOCITY (on / fixed) | |

**Back to the default:** hold **GLO** and turn a knob (or SELECT): that control goes back to its default (a LVL to 0).
GLO itself opens when you let go, unless you turned something meanwhile.

## Controls

| Control | What it does |
| --- | --- |
| SELECT | CUTOFF, on every page |
| PRESET | The 16 preset slots (loads at once; changes not saved are left behind) |
| SAVE | Save: PRESET picks the slot, K1 picks a letter of the name and K2 changes it (7 letters: A-Z, 0-9, - + . / #, space), SAVE again saves (any other button cancels) |
| REC | Held 1 s: the factory preset |
| OCT- / OCT+ | The keys' octave, -4 .. +4 (the keys reach the whole MIDI range, 0 .. 127) |
| ALGORITHM | The way into FX: from any page it opens the first effect in the chain; on the FX pages it moves along the chain (DIRT, MOD, TIME in their order, then FX MORE) |
| SEQ | **TAP TEMPO**: tap 3+ times; the screen counts the taps (TAP 1, TAP 2), then shows the TEMPO |
| ARP | **HOLD** (latch): lit while on. Let go of the keys and the note keeps sounding; the next key you play starts afresh. Turning HOLD off lets the note go. Works for MIDI notes too. Not saved with the patch. |
| PLAY | **FREEZE** (lit): TIME's delay or reverb keeps what it has and takes nothing new, play over it. Short press: only while it is down. Held 0.5 s: latched, let go and it stays; the next press ends it |

The sound you are working on saves itself once no note is sounding; the slots only with SAVE. The 16 factory presets are SPIRALED's own (SPINDIZ, DRIPPLE, DROPPER, ...), played through Spiral.

## MIDI CC

Every knob on the pages below from MIDI CC (any channel, or the one set on SETTINGS), MONSUN's scheme: each page's
K1-K4 in the pages' order from CC 20, going on at CC 102 after the eleventh page (knobs that moved kept their CC; the newest have 14-19 and 85-87); 0..127 spread over the knob's range.

| page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| VOICE | 20 | 21 | 22 | 23 |
| FILTER (old CCs kept) | 24 CUTOFF | 25 RESON | 26 EG LEVEL | 27 HP CUT (on FILTER 2) |
| EG1 (FILT) | 28 | 29 | 30 | 31 |
| EG2 (AMP) | 32 | 33 | 34 | 35 |
| MOD1 | 36 | 37 | 38 | 39 |
| MOD2 | 40 | 41 | 42 | 43 |
| MOD3 | 44 | 45 | 46 | 47 |
| SET | 48 GLIDE | 112 VCO LVL | 50 TRACK | 51 FFM |
| SET 2 | 52 | 53 | 54 | 55 (HP RES, on FILTER 2) |
| DIRT | 56 | 57 | 58 | 59 |
| MOD | 60 | 61 | 62 | 63 |
| TIME | 102 | 103 | 104 | 105 |
| FX MORE | 106 | 107 | 108 | 109 |
| (kept) | | | | 113 FILTER, the switcher (on FILTER) |
| BODY | 14 DETUNE | 15 BALANCE | 49 SUB | 16 NOISE |
| STACK | 19 SHAPE | 85 WIDTH | 86 RING | 87 SYNC |
| ENV SHAPE | 110 EG1 TIME | 111 EG2 TIME | 17 CURVE | 18 JITT |
| CHARACTER | 114 (DRIVE) | 115 | 116 | 117 |
| EG1 DEST | 70 LOOP | 71 VEL | | |
| EG2 DEST | 72 LOOP | 73 VEL | | |
| MOD1 / MOD2 / MOD3 (SYNC, JITT/SMTH, RATE) | 74 / 75 / 76 SYNC | 77 / 78 / 79 JITT/SMTH | 80 / 81 / 82 RATE (random and step) | |
| HOLD (ARP) | 83 (64 and up: on) | | | |
| FREEZE (PLAY) | 89 (64 and up: latched on) | | | |

CC 49 is SUB (on BODY). CC 27 is HP CUT and CC 55 HP RES (both on FILTER 2). CC 115–117 follow the filter, as the knobs do: LADD SLOPE, BASS, COLOR; MS WIDTH, BITE, COLOR;
VARI MORPH, BASS, COLOR; DIODE BASS, ASYM, COLOR. 

**PROGRAM CHANGE** 0..15 picks the slot. The pages that only pick (M DEST, EG DEST, GLOBAL, SETTINGS) are left out, so TAP TEMPO has no CC (STACK's SYNC is CC 87).

## The sound core

`dsp/` is plain C with no tie to the FM-1. To hear it on a computer:

    cc -O2 -Idsp dsp/spiral_core.c tools/render_demo.c -lm -o render_demo && ./render_demo .
    cc -O2 -Idsp dsp/spiral_core.c tools/spiral_render.c -lm -o spiral_render && ./spiral_render .
    cc -O2 -Idsp dsp/spiral_core.c tools/mod_render.c -lm -o mod_render && ./mod_render .

`render_demo` plays every preset; `spiral_render` plays the `Spiral-A` clip for comparison with the Max device, and
through each filter (`filter_*.wav`); `mod_render` plays WNDR, JITT, SMTH, modulators modulating each other and
EG1/EG2 as sources (`mod_*.wav`, and `mods.csv` with their shapes);
`tools/knobcheck.c` turns every parameter from one end to the other and measures what changes.

## Building

    git clone --recursive https://github.com/blisterpop/Spiraled
    X0X_FONTSET=terminus python3 fm1-base/tools/build.py . --host
    build/host/spiraled_host tests/basic.txt build/host

GitHub Actions builds the installable `.fwsc` (spiraled-firmware) and the `.rfm1` for the players (spiraled-rfm1) on every
pull request and push to main (Actions tab > the run > Artifacts). Releases only come from a `v*` tag pushed by hand.
Firmware identity: `FM-1_315` (dev builds `FM-1_31500`).

## Licence

MPL-2.0. MONSUN © 2026 swtdr34mz; the Spiral voice and the SPIRALED changes © 2026 blisterpop. See
[CREDITS.md](CREDITS.md). Unofficial: not made by or connected with M-VAVE or Dreadbox.
