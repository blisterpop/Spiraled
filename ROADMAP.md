# SPIRALED roadmap

Planned for a future update. Not in 1.0.3.

- **UNDO after a preset change.** UNDO in the RANDOM popup can bring back the sound from before the last RANDOM change, even after another preset has been loaded. The undo state is never cleared (`rnd_has` in `app.c`), so the old sound can replace the new preset. Fix: clear the undo state when a preset loads. Test on the device first.
- **Preset banks.** Future versions may have a better way to handle banks of presets. Restoring a SPBK backup currently replaces every saved bank, so a safer restore flow is needed.
- **TAP TEMPO MIDI CC.** SEQ is TAP TEMPO, and it has no CC: the CC table leaves out the pages that only pick.
