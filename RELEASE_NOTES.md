**SPIRALED v1.0.4**

1.0.4 changes nothing in the sound or the controls: new screenshots of the SPIRALED screens (for the README and the Firmware Hub card), and these notes and the quick start corrected.

New to SPIRALED? Start with the [quick start](https://github.com/blisterpop/Spiraled/blob/main/QUICK_START.md).

- Jimmy Lem's Spiral voice (his Max for Live synth, 2025)
- A new look: warm off-white screens, deep red and dark blue, flat dark gray knobs, Barlow Semi Condensed type, one thin line for the live graphics
- STEP modulators have their own RATE; sync from 16 BARS to 1/128
- Four filters: LADD (a ladder), MS, VARI, DIODE, picked with K1 on the FILTER page; HOME opens their CHARACTER page
- EG1 (FILT) and EG2 (AMP): the envelopes renamed, and each with its own DEST page (a level to all 35 destinations)
- Modulators (MOD1 to MOD3): new LFO wave WNDR; a JITT/SMTH knob each; MOD1..MOD3 RATE and LVL as destinations (they modulate each other)
- JUICE 0 .. 0.75 (default 0.25) and WARP 4 .. 100 Hz: narrowed to where they sound best
- BODY: two detuned copies of one of the Spiral's saws (DETUNE, BALANCE), SUB and NOISE (white, or steps that follow the note)
- STACK: the two copies' SHAPE (saw, square, triangle) and WIDTH, RING (the Spiral times the copies) and SYNC, all four also as destinations; sounds saved before carry over
- D LVL: a destination that moves DIRT's LVL knob (SPLIT, GEIGER's SHAPE, BIT CRUSH's BITS, the level)
- ENV SHAPE: EG1 TIME, EG2 TIME, and CURVE (swell .. line .. fast) and JITT for both envelopes
- FX ORDER: press FX on DIRT, MOD or TIME to pick it up, SELECT moves it, FX puts it down; saved with the sound
- DIRT: nine types: FUZZ, SPLIT and GEIGER are new; every other type changed a little (see the README)
- The effects are called DIRT, MOD and TIME (were FX1, FX2, FX3)
- FREEZE (PLAY) holds TIME for good; on the delays the TIME knobs turn into the frozen loop's PITCH (right is up); let go, it fades with the amp RELEASE
- RANDOM: hold GLO for a popup (K1 picks, GLO chooses): RAND LITE, RAND MED, RAND WILD change 3, 8 or 16 of the controls; INIT; UNDO; CANCEL
- HOLD (ARP): latches the keys: let go and the note keeps sounding, the next key starts afresh; not saved with the patch
- GLO: hold GLO and turn a knob (or SELECT) to put that control back to its default
- TAPE, a lo-fi delay of up to 8 bars; TREMOLO and VIBRATO in MOD; FEED on MOD is lo-fi too; SPD from 0.01 to 20 Hz; destination MOD SPD
- DRFT: a destination for all the TIME effects (the delays' pitch, the reverbs' drift), and a knob on TAPE and PING PONG
- HOME cycles CHARACTER, VOICE, BODY, STACK, then round again; from any other page HOME opens CHARACTER
- ALGO goes into the FX chain from any page
- 16 factory presets (SPIRALED's own), used when a bank is empty
- SAVE with a name: PRESET picks the slot, K1 moves along the letters, K2 changes the letter; SAVE again saves
- TAP TEMPO on SEQ: tap 3 or more times (30 to 300 BPM)
- COLOR: a tone control of ±8 dB in two-octave bands, also a destination (COL); CV2 removed
- FILTER 2: HP CUT and HP RES; CHARACTER: MS has DRIVE, WIDTH, BITE, COLOR; VARI BASS; DIODE ASYM
- EG1 DEST and EG2 DEST: K3 LOOP (OFF, 50 ms .. 8 s), K4 VEL (how much velocity scales it)
- Animated logo at power-on; any key or button skips it
- A fork of MONSUN by swtdr34mz (MPL-2.0)
