Free loop chopper with step sequencer for macOS (Apple Silicon), VST3, Audio Unit, CLAP and Standalone. By Dani Koenig.
CHOP and Grinder in one: drop in a loop, 16 steps play its slices in a new order, a kick gives you the pulse.

### v2.1.0
- **KEYBOARD RANGE** in the menu (three lines, top right): puts pad 1 on C0, C1, C2, C3 or C4, so small keyboards reach the pads without octave buttons. The notes for the patterns and DRAG MIDI move along
- **Learn**: press the lowest key of your keyboard and it lands there
- **Start new instances on** remembers your choice for KEEPER, CHOP, CHOPPER and Repetitor. C1 stays the standard, older projects play as before

### v2.0.2
- Fix: with **GATE** on, clicking a pad plays its slice only while you hold the mouse. GATE is still off by default

### v2.0.1
- **MONO** means one hit per step in the grid too: a new hit in a column replaces the old one, RANDOM and the dice make one hit per step. Extra hits from POLY stay stored but grey and silent while MONO is on, back in POLY they play again
- DRAG MIDI in MONO exports only the hits you hear

### v2.0.0
CHOPPER is rebuilt as a drum machine for your loop. Projects made with 1.x keep their loop and slices, the patterns start fresh.
- **16 pads**, pad 1 top left, playable from MIDI (C1 to D#2), with a pad panel: pitch, level, pan, color, attack, decay, delay, room, reverse, choke
- **Drum grid**: rows are the pads, columns the steps, on black. Every slice has its own colour on pads, markers and hits, the playing step lights up blue
- **Lanes like on the OXI ONE**: velocity, gate, chance, ratchet, filter and pitch, one value per step, drawn with the mouse, each lane with its own length
- **FILTER** card: cutoff, resonance, envelope and decay, a low-pass for every hit
- **MONO / POLY**, mono by default. RATE starts at 1/8
- **Marker handles** with numbers, pad colours and a lock you can click
- **INIT** in the menu sets everything back to start
- Gone: kick, channel strips per step, FEEL, RE-ROLL, snapshots, transient and clipper card (DRIVE is in OUT)

### v1.2.1
- **MONO** next to GATE: every new slice fades out all others, like a REX player in mono. The kick is not affected

### v1.2.0
- **LOCK + RE-ROLL**: lock the steps you like, RE-ROLL gives every other step a new slice. Rhythm and mixer stay. CHOP IT also leaves locked steps alone
- **FEEL**: CHANCE, NUDGE, RND PITCH and TIGHT change how the pattern plays, for all steps at once
- **FADE** per step: SOFT, MED or LONG for softer slices
- **SPLIT 2 / SPLIT 4**: cuts the selected slice into equal parts
- The window is a little taller to make room for the new row

### v1.1.0
- **OFFSET** in every channel strip: plays the step 1 to 3 sixteenths later, so a hi-hat lands on the off-beat or a clap on the two. Also in DRAG LOOP and DRAG MIDI
- **SHIFT < >**: moves the whole pattern one step earlier or later
- **ALL** in DELAY and ROOM: sends every step to the effect at once, on top of the sends in the strips

### v1.0.0 - first release
- **LOOPS**: folder browser with preview. While the sequencer runs, a click swaps the loop in place: pattern, mixer and tempo stay. **A / B** compares the last two loops
- Length and tempo of a loop are detected when you load it
- Slicing from CHOP: TRANSIENT or GRID, markers with lock and zoom, up to 16 slices
- **16 channel strips, one per step**: slice, ON / MUTE, OCT, COLOR, DELAY, ROOM, GAIN, PITCH, volume. Right-click: reverse and repeats
- **ORIGINAL** and **CHOP IT** with AMOUNT, DENSITY and UNDO. Patterns A to D with their own rate and length
- Follows the DAW, runs on its own with PLAY, or from held keys
- **KICK** generator with 6 patterns, ghosts and fills
- **DRAG LOOP**, **DRAG + KICK**, **DRAG MIDI**, 1 to 8 bars
- Transient designer, tempo-synced delay, room, clipper, mixer snapshots, 4 themes, manuals in English and German
- Signed and notarized installer and uninstaller
