# CHOPPER, concept (draft, 21.12.2026)

## Idea
Loop in. Sequencer out. A loop (percussion, drums, anything) is cut into slices like in CHOP. A step sequencer from Grinder plays the slices in a new order. A kick generator runs alongside. The result is dragged out as audio or MIDI, with or without the kick.

## Sequencer (from Grinder)
- 16 steps, up to 32 later; rates, swing, order (forward, reverse, ping-pong, random), host sync and latch from the Grinder core
- Per step: slice (1-16 or "original"), pitch (+-12 st, fine), volume, probability, ratchet (1-4), mode (on, mute, skip)
- Pattern "Original": plays the slices in the order of the loop (ReCycle style); mutations from there (density, random, reverse steps)
- "Chop it" button: new pattern, with an amount of deviation
- Patterns A-D, switchable
- Clock: host transport; in the standalone its own transport (play/stop, BPM). A MIDI note can also start the pattern (as in Grinder)

## Kick generator
- Own channel, own level, optional separate output
- Patterns (16 steps): floor `x...x...x...x...`, offbeat `..x...x...x...x.`, broken 3-3-2 `x..x..x.x..x..x.`, half-time `x.......x.......`, techno rolling `x...x...x...x.x.`, breakbeat `x.....x...x.....`
- Ghost amount, swing, fill every 4 or 8 bars
- Sound: kick synth (tune, decay, punch, click, drive); own sample later

## Output
- Drag audio and MIDI as in CHOP, new: with or without kick

## Layout
Same design as CHOP and Grinder. CHOP window (display, slice, pads, mixer, FX) with a sequencer strip under the display and a kick section at the right.

## Steps
1. Code base (done): CHOP 1.6 as CHOPPER
2. Sequencer core into the processor, slices as notes, tests
3. Sequencer strip in the editor
4. Kick generator
5. Drag with/without kick, manual, release 1.0
