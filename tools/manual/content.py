try:
    from lib import install_text
except ImportError:
    pass

CONTENT = {
"title": "CHOPPER", "file": "Chopper", "repo": "chopper",
"accent": "#ff9a4d", "accent2": "#4d8dff",
"en": {
 "subtitle": "Slicer sampler",
 "kind": "Instrument for macOS (Apple Silicon)  \xb7  VST3, Audio Unit, CLAP and Standalone",
 "by": "by Dani Koenig",
 "intro": ("CHOPPER cuts a drum loop into slices and puts them on 16 pads. Every cut lands on a zero crossing, so nothing clicks. "
           "Each pad has its own mixer channel with a DJ filter, delay and room sends and mute groups like on an MPC. "
           "A transient designer, a clipper and the output finish the sound."),
 "note": "The slices play like REX files: no time-stretch. Set the loop length in bars and CHOPPER knows the original tempo.",
 "blocks": [],
 "quick_title": "Quick start",
 "quick": [
   ("1. Load", "Put <b>CHOPPER</b> on an instrument track. Drop a loop on the window or click the display."),
   ("2. Length", "Set <b>BARS</b> to the loop length. The header shows host tempo and loop tempo."),
   ("3. Slice", "<b>TRANSIENT</b> with SENSITIVITY, or <b>GRID</b> with 4, 8 or 16 slices and SNAP."),
   ("4. Play", "Play the pads from C1 or drag <b>DRAG MIDI</b> into your DAW to get the loop back as MIDI."),
 ],
 "first": "First beat: drag DRAG MIDI onto the track, then move notes around, put the snare on pad group 1 with the hats, and send it to the delay.",
 "sections": [
  ("#4d8dff", "DISPLAY", [
    ("LOAD", "Drop a WAV, AIFF or FLAC file on the window, or click the display or the file name. CHOPPER keeps a copy, so the project still works when the original moves."),
    ("MARKERS", "Click the marker strip at the top to add a marker. Drag a marker to move it, drag it up or down out of the display to delete it. Double-click works too. Markers snap to a zero crossing, hold Alt (Option) to place them freely."),
    ("START", "In TRANSIENT marker 1 can be moved or deleted, then the next marker becomes 1. Everything before it does not play, DRAG MIDI keeps the timing. In GRID marker 1 stays at the start."),
    ("ZOOM", "Mouse wheel or pinch zooms in at the mouse. Shift + wheel or a sideways swipe scrolls. When zoomed, the bar at the bottom shows the whole loop: drag it to scroll, double-click it to see the whole loop again."),
    ("LOCK", "In TRANSIENT every marker you add or move gets a lock and stays when you turn SENSITIVITY. Cmd-click a marker to lock or unlock it, right-click for more. A deleted marker does not come back and no other one takes its place. Right-click a free spot for Lock all, Unlock all and Reset markers. Quick way: SENSITIVITY up, Lock all, drag out the wrong ones, SENSITIVITY down."),
    ("16 SLICES", "Locked markers always play. The rest of the 16 slices are filled with the strongest hits. Markers over 16 show as grey triangles at the bottom and do not play; lock one to make it play."),
    ("SLICES", "Click and hold a slice to hear it, release to stop. Drag a slice onto a pad to put it there."),
    ("READOUT", "While you turn a control, the top line shows its name and value."),
  ]),
  ("#ff9a4d", "SLICE", [
    ("MODE", "TRANSIENT cuts at the hits. GRID cuts into equal parts."),
    ("SENSITIVITY", "TRANSIENT only: more sensitivity, more slices. Low values give few slices (from 4), from the middle up to 16. With evenly loud hits (shaker, hats) the ones on the beat win. All the way left only the locked markers stay."),
    ("BARS", "Length of the loop: 1, 2, 4 or 8 bars. Gives the original tempo and the MIDI export. When you load a loop, CHOPPER picks the value that fits the host tempo."),
    ("EJECT", "The × in the display removes the sample. The slot is empty, the mixer stays."),
    ("SLICES / SNAP", "GRID only: 4, 8 or 16 slices. SNAP moves each cut to the nearest hit, good for loops with swing."),
  ]),
  ("#ff9a4d", "PADS", [
    ("PADS", "16 pads, pad 1 bottom left on C1 up to pad 16 on D#2. Play with MIDI or the mouse (higher on the pad = louder). They light up when they play."),
    ("DRAG SLICE", "Drags the selected slice as WAV file into your DAW."),
    ("DRAG MIDI", "Drags a MIDI clip that plays the loop with the pads, in the loop's original timing."),
    ("DRAG AUDIO", "Renders the loop through mixer and effects as it is set right now and drags it as WAV into an audio track. Delay and room tails are folded into the start, so the file loops seamlessly (settings menu: switch off for the full tail)."),
    ("DRAG TAKE", "CHOPPER always records its output. Play, ride the faders, throw delays, then drag the last bars (BARS) as WAV, cut on the bar lines of the DAW."),
    ("VEL", "Velocity sensitivity for all pads: 0 % every hit equally loud, 100 % full velocity."),
    ("GATE", "On (default): a slice plays only as long as its MIDI note, like REX files. Take the DRAG MIDI clip, keep the groove and move notes to other pads for variations, nothing overlaps. Off: every slice plays to its end."),
  ]),
  ("#ff9a4d", "MIXER", [
    ("A / B", "Shows pads 1-8 or 9-16. Hidden channels keep running and can be automated."),
    ("COLOR", "DJ filter: middle off, left low-pass (darker), right high-pass (thinner), with a little resonance."),
    ("DELAY / ROOM", "Sends to the effects, after the fader."),
    ("GAIN / FADER", "Level of the channel. Fader all the way down = off. The fader lights up when its pad plays."),
    ("BOUNCE", "Like the alternating loop of the Akai S950: when a slice is shorter than the MIDI note is held, it keeps playing backwards from its end, then forwards again, until you let go. Needs GATE. Off by default."),
    ("PITCH", "Tunes the slice of this channel, up to one octave down or up (+-12 st). Very fine around the middle (hundredths of a semitone), coarser towards the ends. Double-click resets. Like on an old hardware sampler, pitch changes the speed: higher is shorter, lower is longer. Works live, also on MIDI. Saved in your own snapshots."),
    ("GROUP", "Mute groups like on an MPC: pads in the same group cut each other off, e.g. open and closed hi-hat."),
    ("SEL", "Selects the pad and its slice (for DRAG SLICE)."),
    ("RESET", "Sets all 16 channels back to default. Then the button shows UNDO RESET. Slices, pads and effects stay. Double-click a single control to reset only that one."),
    ("SNAPSHOTS", "Pop-up with 6 grooves made only with volume (STRAIGHT, DOWNBEAT, OFFBEAT, SHUFFLE, LAID BACK, GHOST). A groove sets each fader by where its slice sits in the beat (1, e, &, a), so loud-soft-medium accents give a swing feel without moving the timing. <b>Save snapshot</b> stores your own: faders, gain, color, sends, mute groups, delay and room. Undo, delete and the snapshot folder are in the same menu. A * after the name means you changed something since."),
    ("MIDI NOTES", "Snapshots also sit on MIDI notes from C3 up, in the order of the menu (C3 STRAIGHT, C#3 DOWNBEAT and so on). Switch grooves live; DRAG TAKE records it."),
    ("DEPTH", "How strong the volume pattern is: 100 % = full, 0 % = all faders at 0 dB. Works relative, so your own fader moves stay."),
    ("LINK", "Couples channel 1 with 9, 2 with 10 and so on: every control moves on both banks. When you switch it on, bank B takes the values of bank A. Made for loops where pads 9-16 repeat pads 1-8. It couples what you move by hand; DAW automation stays per channel."),
  ]),
  ("#ff9a4d", "EFFECTS", [
    ("TRANSIENT", "ATTACK and SUSTAIN from -100 to +100 for all pads, computed per hit. ON switches it."),
    ("DELAY", "Tempo-synced delay. Presets CLEAN, SLAP, TAPE, DUB, THROW and Ping-Pong in the pop-up. TIME, FEEDBK (over 100 % it builds up), TONE, RETURN."),
    ("ROOM", "Short drum room. Presets TIGHT, BOOTH, STUDIO, GARAGE, WIDE. SIZE, DECAY, TONE, RETURN."),
    ("CLIPPER", "SOFT or HARD, ON, DRIVE and MIX. MIX below 100 % blends the original back in (parallel clipping)."),
    ("OUTPUT", "GAIN and a meter."),
  ]),
  ("#4d8dff", "SETTINGS", [
    ("THEME", "Three-line button top right: Init, Light Gray, Dark, Colorblind. Also the switch for folding the tails in DRAG AUDIO, and <b>Init</b> below it: empty sample slot, all settings back to start."),
  ]),
 ],
 "recipes": [
   ("Hi-hat choke", "Closed and open hat on two pads, both GROUP 1: the closed hat cuts the open one."),
   ("Dub snare", "Snare channel DELAY send up, preset DUB, a bit of COLOR to the left."),
   ("Tight break", "TRANSIENT ATTACK +40, SUSTAIN -50, ROOM preset TIGHT, CLIPPER SOFT with DRIVE 6 dB."),
   ("Swing loop", "GRID 16 with SNAP on: the grid follows the swung hits."),
   ("Print a performance", "Let the DAW play, ride faders and delay sends for a few bars, then drag DRAG TAKE onto an audio track."),
 ],
 "tips": [
   "Everything is stored in the DAW project, including the loop, markers, locks and pad layout.",
   "Every control can be automated, also on the hidden bank.",
   "CHOPPER runs in the host tempo; delay times follow it.",
 ],
 "install": "",
},
"de": {
 "subtitle": "Slicer-Sampler",
 "kind": "Instrument für macOS (Apple Silicon)  \xb7  VST3, Audio Unit, CLAP und Standalone",
 "by": "von Dani Koenig",
 "intro": ("CHOPPER schneidet einen Drum-Loop in Slices und legt sie auf 16 Pads. Jeder Schnitt liegt auf einem Nulldurchgang, damit nichts knackt. "
           "Jedes Pad hat einen eigenen Mixer-Kanal mit DJ-Filter, Sends für Delay und Room und Mute Groups wie bei der MPC. "
           "Ein Transient Designer, ein Clipper und der Output machen den Rest."),
 "note": "Die Slices spielen wie REX-Dateien: kein Time-Stretch. Gib die Loop-Länge in Takten an, dann kennt CHOPPER das Original-Tempo.",
 "blocks": [],
 "quick_title": "Schnellstart",
 "quick": [
   ("1. Laden", "<b>CHOPPER</b> auf eine Instrumentenspur legen. Einen Loop ins Fenster ziehen oder ins Display klicken."),
   ("2. Länge", "<b>BARS</b> auf die Loop-Länge stellen. Oben stehen Host-Tempo und Loop-Tempo."),
   ("3. Schneiden", "<b>TRANSIENT</b> mit SENSITIVITY oder <b>GRID</b> mit 4, 8 oder 16 Slices und SNAP."),
   ("4. Spielen", "Die Pads ab C1 spielen oder <b>DRAG MIDI</b> in die DAW ziehen, dann kommt der Loop als MIDI zurück."),
 ],
 "first": "Erster Beat: DRAG MIDI auf die Spur ziehen, Noten verschieben, die Hats in GROUP 1 legen und die Snare ins Delay schicken.",
 "sections": [
  ("#4d8dff", "DISPLAY", [
    ("LADEN", "Eine WAV-, AIFF- oder FLAC-Datei ins Fenster ziehen oder ins Display bzw. auf den Dateinamen klicken. CHOPPER legt eine Kopie an, das Projekt funktioniert auch, wenn das Original verschoben wird."),
    ("MARKER", "Klick in die Marker-Leiste oben setzt einen Marker. Marker ziehen zum Verschieben, nach oben oder unten aus dem Display ziehen löscht ihn. Doppelklick geht auch. Marker rasten auf einem Nulldurchgang ein, mit gedrückter Alt-Taste (Option) frei setzen."),
    ("START", "Bei TRANSIENT lässt sich Marker 1 verschieben oder löschen, dann wird der nächste Marker zur 1. Alles davor spielt nicht, DRAG MIDI behält das Timing. Bei GRID bleibt Marker 1 am Anfang."),
    ("ZOOM", "Mausrad oder Pinch zoomt an der Mausposition. Shift + Mausrad oder seitlich wischen scrollt. Beim Zoomen zeigt der Balken unten den ganzen Loop: ziehen zum Scrollen, Doppelklick zeigt wieder den ganzen Loop."),
    ("LOCK", "Bei TRANSIENT bekommt jeder Marker, den du setzt oder verschiebst, ein Schloss und bleibt, wenn du SENSITIVITY drehst. Cmd-Klick auf einen Marker sperrt oder entsperrt ihn, Rechtsklick zeigt mehr. Ein gelöschter Marker kommt nicht wieder, und kein anderer rückt nach. Rechtsklick auf eine freie Stelle: Lock all, Unlock all und Reset markers. Schneller Weg: SENSITIVITY hoch, Lock all, falsche Marker rausziehen, SENSITIVITY runter."),
    ("16 SLICES", "Gesperrte Marker spielen immer. Die restlichen der 16 Slices füllen die stärksten Schläge. Marker über 16 erscheinen als graue Dreiecke unten und spielen nicht; sperren holt einen dazu."),
    ("SLICES", "Slice anklicken und halten spielt sie, loslassen stoppt. Eine Slice auf ein Pad ziehen legt sie dort hin."),
    ("ANZEIGE", "Beim Drehen zeigt die obere Zeile Name und Wert des Reglers."),
  ]),
  ("#ff9a4d", "SLICE", [
    ("MODE", "TRANSIENT schneidet an den Schlägen. GRID schneidet in gleiche Teile."),
    ("SENSITIVITY", "Nur TRANSIENT: mehr Sensitivity, mehr Slices. Tiefe Werte geben wenige Slices (ab 4), ab der Mitte bis 16. Bei gleich lauten Schlägen (Shaker, Hats) gewinnen die auf dem Beat. Ganz links bleiben nur die gesperrten Marker."),
    ("BARS", "Länge des Loops: 1, 2, 4 oder 8 Takte. Ergibt das Original-Tempo und den MIDI-Export. Beim Laden wählt CHOPPER den Wert, der zum Host-Tempo passt."),
    ("AUSWERFEN", "Das × im Display wirft den Sample aus. Der Slot ist leer, der Mixer bleibt."),
    ("SLICES / SNAP", "Nur GRID: 4, 8 oder 16 Slices. SNAP schiebt jeden Schnitt auf den nächsten Schlag, gut für Loops mit Swing."),
  ]),
  ("#ff9a4d", "PADS", [
    ("PADS", "16 Pads, Pad 1 unten links auf C1 bis Pad 16 auf D#2. Spielen per MIDI oder Maus (weiter oben auf dem Pad = lauter). Sie leuchten beim Spielen."),
    ("DRAG SLICE", "Zieht die gewählte Slice als WAV-Datei in die DAW."),
    ("DRAG MIDI", "Zieht einen MIDI-Clip in die DAW, der den Loop mit den Pads im Original-Timing spielt."),
    ("DRAG AUDIO", "Rechnet den Loop mit Mixer und Effekten so, wie alles gerade eingestellt ist, und zieht ihn als WAV in eine Audiospur. Delay- und Room-Fahnen werden an den Anfang gefaltet, damit die Datei nahtlos loopt (im Settings-Menü abschaltbar für die ganze Fahne)."),
    ("DRAG TAKE", "CHOPPER nimmt seinen Ausgang ständig auf. Spielen, Fader fahren, Delays reingeben, dann die letzten Takte (BARS) als WAV rausziehen, geschnitten auf die Taktgrenzen der DAW."),
    ("VEL", "Velocity Sensitivity für alle Pads: 0 % jeder Schlag gleich laut, 100 % volle Anschlagstärke."),
    ("GATE", "An (Standard): eine Slice spielt nur so lange wie ihre MIDI-Note, wie bei REX-Files. DRAG MIDI nehmen, Groove behalten und Noten auf andere Pads schieben für Variationen, nichts überlagert sich. Aus: jede Slice spielt bis zu ihrem Ende."),
  ]),
  ("#ff9a4d", "MIXER", [
    ("A / B", "Zeigt Pad 1-8 oder 9-16. Die versteckten Kanäle laufen weiter und sind automatisierbar."),
    ("COLOR", "DJ-Filter: Mitte aus, links Tiefpass (dumpfer), rechts Hochpass (dünner), mit etwas Resonanz."),
    ("DELAY / ROOM", "Sends zu den Effekten, nach dem Fader."),
    ("GAIN / FADER", "Pegel des Kanals. Fader ganz unten = aus. Der Fader leuchtet auf, wenn sein Pad spielt."),
    ("BOUNCE", "Wie der Alternating Loop des Akai S950: Ist die Slice kürzer als die MIDI-Note gehalten wird, läuft sie vom Ende rückwärts weiter, dann wieder vorwärts, bis du loslässt. Braucht GATE. Standardmässig aus."),
    ("PITCH", "Stimmt den Slice dieses Kanals, bis zu eine Oktave tiefer oder höher (+-12 st). Um die Mitte sehr fein (Hundertstel-Halbtöne), zu den Enden gröber. Doppelklick setzt zurück. Wie bei einem alten Hardware-Sampler ändert Pitch die Geschwindigkeit: höher ist kürzer, tiefer ist länger. Wirkt live, auch per MIDI. Wird in eigenen Snapshots gespeichert."),
    ("GROUP", "Mute Groups wie bei der MPC: Pads derselben Gruppe schneiden sich ab, z.B. offene und geschlossene Hi-Hat."),
    ("SEL", "Wählt das Pad und seine Slice (für DRAG SLICE)."),
    ("RESET", "Setzt alle 16 Kanäle zurück. Danach heisst der Button UNDO RESET. Slices, Pads und Effekte bleiben. Doppelklick auf einen Regler setzt nur diesen zurück."),
    ("SNAPSHOTS", "Pop-up mit 6 Grooves nur aus Lautstärke (STRAIGHT, DOWNBEAT, OFFBEAT, SHUFFLE, LAID BACK, GHOST). Ein Groove stellt jeden Fader danach, wo seine Slice im Schlag liegt (1, e, &, a). So entsteht mit laut-leise-mittel ein Swing-Gefühl, ohne das Timing zu verschieben. <b>Save snapshot</b> speichert deinen eigenen: Fader, Gain, Color, Sends, Mute Groups, Delay und Room. Rückgängig, Löschen und der Snapshot-Ordner sind im selben Menü. Ein * nach dem Namen heisst: seither verändert."),
    ("MIDI-NOTEN", "Die Snapshots liegen auch auf MIDI-Noten ab C3, in der Reihenfolge des Menüs (C3 STRAIGHT, C#3 DOWNBEAT usw.). So wechselst du live, DRAG TAKE nimmt es auf."),
    ("DEPTH", "Wie stark das Lautstärke-Muster wirkt: 100 % = voll, 0 % = alle Fader auf 0 dB. Wirkt relativ, deine eigenen Fader-Änderungen bleiben."),
    ("LINK", "Koppelt Kanal 1 mit 9, 2 mit 10 usw.: Jeder Regler bewegt sich auf beiden Bänken. Beim Einschalten übernimmt Bank B die Werte von Bank A. Gedacht für Loops, in denen die Pads 9-16 die Pads 1-8 wiederholen. Gekoppelt wird, was du von Hand bewegst, DAW-Automation bleibt pro Kanal."),
  ]),
  ("#ff9a4d", "EFFEKTE", [
    ("TRANSIENT", "ATTACK und SUSTAIN von -100 bis +100 für alle Pads, pro Schlag gerechnet. ON schaltet ihn."),
    ("DELAY", "Delay im DAW-Tempo. Presets CLEAN, SLAP, TAPE, DUB, THROW und Ping-Pong im Pop-up. TIME, FEEDBK (über 100 % schaukelt es sich auf), TONE, RETURN."),
    ("ROOM", "Kurzer Drum-Room. Presets TIGHT, BOOTH, STUDIO, GARAGE, WIDE. SIZE, DECAY, TONE, RETURN."),
    ("CLIPPER", "SOFT oder HARD, ON, DRIVE und MIX. MIX unter 100 % mischt das Original dazu (Parallel-Clipping)."),
    ("OUTPUT", "GAIN und Pegelanzeige."),
  ]),
  ("#4d8dff", "SETTINGS", [
    ("THEME", "Drei-Linien-Button oben rechts: Init, Light Gray, Dark, Colorblind. Dort auch der Schalter für das Falten der Fahnen bei DRAG AUDIO und darunter <b>Init</b>: Sample-Slot leer, alle Einstellungen auf Anfang."),
  ]),
 ],
 "recipes": [
   ("Hi-Hat abschneiden", "Geschlossene und offene Hat auf zwei Pads, beide GROUP 1: Die geschlossene schneidet die offene ab."),
   ("Dub-Snare", "Beim Snare-Kanal den DELAY-Send hoch, Preset DUB, COLOR etwas nach links."),
   ("Knackiger Break", "TRANSIENT ATTACK +40, SUSTAIN -50, ROOM-Preset TIGHT, CLIPPER SOFT mit DRIVE 6 dB."),
   ("Loop mit Swing", "GRID 16 mit SNAP: Das Raster folgt den geswingten Schlägen."),
   ("Performance festhalten", "Die DAW laufen lassen, ein paar Takte lang Fader und Delay-Sends fahren, dann DRAG TAKE auf eine Audiospur ziehen."),
 ],
 "tips": [
   "Alles wird im DAW-Projekt gespeichert, auch Loop, Marker, Locks und Pad-Belegung.",
   "Jeder Regler ist automatisierbar, auch auf der versteckten Bank.",
   "CHOPPER läuft im DAW-Tempo, die Delay-Zeiten folgen ihm.",
 ],
 "install": "",
},
}
for _l in ("en", "de"):
    CONTENT[_l]["install"] = install_text(_l, "Chopper", "chopper", "CHOPPER")
