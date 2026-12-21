Free loop chopper for macOS (Apple Silicon), VST3, Audio Unit, CLAP and Standalone. By Dani Koenig.
CHOP and Grinder in one: drop in a loop, the sequencer plays its slices in a new order, a kick gives you the pulse.

### v0.1.0 - first test version
- Slicing from CHOP 1.6: markers with lock and zoom, TRANSIENT or GRID, up to 16 slices
- **16 channel strips, one per step**: slice (drag up or down, or drop one from the display), ON / MUTE, OCT (each click one octave further, Shift goes back), COLOR, DELAY, ROOM, GAIN, PITCH and a volume fader. Right-click: reverse and repeats
- Follows the DAW, runs on its own with PLAY, or starts from held keys (KEYS, E2 to G2). MIDI notes C1 to D#2 play the strips by hand
- **ORIGINAL** puts the loop on the steps, **CHOP IT** makes a new pattern from it. AMOUNT: how far away, DENSITY: how many hits. UNDO goes back
- Patterns **A to D**, each with its own rate and number of steps, switchable by MIDI note or automation. The first loop fills them: A original, B to D more and more chopped
- **KICK** generator with 6 patterns (four on the floor, offbeat, broken 3-3-2, half-time dub, rolling, breakbeat), ghosts, fills, tune, decay, punch, click. Also on B0
- Drag out: **DRAG LOOP** (without kick), **DRAG + KICK**, **DRAG MIDI**, 1 to 8 bars
