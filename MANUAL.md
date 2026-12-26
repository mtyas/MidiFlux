# MidiFlux: user manual
Developed by **mtyas** | VST3, CLAP, AU and standalone for Windows, macOS and Linux

## Contents
1. [What it does](#1-what-it-does)
2. [Installing](#2-installing)
3. [The window](#3-the-window)
4. [The rack](#4-the-rack)
5. [The timeline](#5-the-timeline)
6. [The 19 modules](#6-the-19-modules)
7. [Keyboard and notes](#7-keyboard-and-notes)
8. [Presets and projects](#8-presets-and-projects)
9. [MIDI learn and automation](#9-midi-learn-and-automation)
10. [Questions and answers](#10-questions-and-answers)

---

## 1. What it does

MidiFlux sits between your keyboard or your DAW and your synths. The notes you play pass through a rack of modules, which turn them into chords, arpeggios, rhythms, echoes and variations. MidiFlux makes no sound of its own: send its MIDI output to an instrument.

<p align="center">
  <img src="docs/images/midiflux_full.png" alt="The MidiFlux window" width="100%">
</p>

Two colours mean the same everywhere in the window: **sand** is what comes in, **teal** is what goes out and what you have set.

---

## 2. Installing

Copy the plugin to the folder where your DAW looks for it, then let the DAW scan again.

| | Windows | macOS | Linux |
| :--- | :--- | :--- | :--- |
| **VST3** | `C:\Program Files\Common Files\VST3\` | `/Library/Audio/Plug-Ins/VST3/` | `~/.vst3/` |
| **CLAP** | `C:\Program Files\Common Files\CLAP\` | `/Library/Audio/Plug-Ins/CLAP/` | `~/.clap/` |
| **AU** | | `/Library/Audio/Plug-Ins/Components/` | |
| **Standalone** | `MidiFlux.exe`, in any folder | `MidiFlux.app`, in Applications | `MidiFlux`, in any folder |

---

## 3. The window

Drag the bottom right corner to make the window larger or smaller. Everything in it grows along. The project remembers the size and which parts were open.

### At the top
| | |
| :--- | :--- |
| **Undo, Redo** | Take back or repeat the last changes. One drag is one step. Also Cmd/Ctrl+Z and Cmd/Ctrl+Shift+Z |
| **Key and scale** | What the modules use as the key. They are faint while the timeline chooses the key |
| **Timeline** | Shows the [timeline](#5-the-timeline), which changes the key along your song |
| **Preset** | Click the name for a list where you can search and mark favourites. The arrows step through the presets. **File** saves, loads and removes them |
| **+ Module** | Adds a module at the end of the rack |
| **Dice** | Builds a new rack at random. Undo brings the old one back |
| **Lock** | Freezes the random choices of every module. Each bar of the song then sounds the same every time you play it, also when the DAW loops or you start in the middle. Turn it off and on again for another variation. The DAW must be playing |
| **MPE** | For controllers that bend, press and slide every key on its own (channel 1 for everything, channels 2 to 16 for single notes). Every note then leaves on a channel of its own, with the expression of the key it came from: all notes of a chord bend together, arpeggios play each key with its own pressure, and echoes keep the bend they had when the key was let go. Set the synth that follows to MPE (lower zone, 15 channels) with the same bend range as the controller. Saved with the project, not in presets |
| **Keys** | Shows or hides the keyboard |
| **Bypass** | Passes all notes through unchanged |
| **Panic** | Ends all notes that hang |

### Setting values
- **Turn** a knob by dragging up or down. Hold **Shift** for fine steps. The mouse wheel works too.
- **Click the number** below a knob to type a value. Notes can be typed by name, such as `F#3`.
- **Double-click** a knob for its usual value.
- **Right-click** a control for MIDI learn, a reset, and its name in your DAW's automation list.
- **Drag in the pictures.** Every round grip stands for one or two settings. The value is shown while you drag. Double-click a grip for the usual value, right-click it for the menu.
- A control that is **faint** does nothing at the moment, because another setting switches it off.
- Hold the mouse still over anything to read what it does.

---

## 4. The rack

Notes pass through the modules from left to right, row by row. The picture at the top of a module shows what it does with the notes, as it happens.

<p align="center">
  <img src="docs/images/midiflux_rack_blocks.png" alt="Three modules" width="100%">
</p>

- **Add a module** by clicking its name in the list, or drag the name to where you want it. **+ Module** does the same with a menu.
- **Move a module** by dragging its title. A line shows where it will go.
- **Power** switches a module off and on. Notes that sound are ended properly, so nothing hangs.
- **Solo** leaves out all modules that are not on solo.
- **Dice** sets all controls of this module at random.
- **...** has more: move, duplicate, reset, remove.

### Series and Parallel
- **Series**: the module gets the notes of the module before it. A Chord Generator followed by an Arpeggiator plays broken chords.
- **Parallel**: the module gets the notes you play, and adds its own to those of the modules before it. Use it to keep a melody as it is while a second module plays along.

The first module always gets the notes you play.

### Modules that need the DAW to play
The Euclidean Rhythms module and an Arpeggiator set to *DAW Sync* follow your DAW's position. While the DAW stands still their picture says *Press play in your DAW*.

---

## 5. The timeline

The timeline changes key and scale along the song, so that all modules follow your chords.

<p align="center">
  <img src="docs/images/midiflux_scale_sequencer.png" alt="The timeline" width="100%">
</p>

- **Off / On** starts and stops using it. While it is on, the key and scale at the top of the window are not used.
- Each block is as wide as it is long. **Drag its right edge** for the length, from a quarter of a bar to 16 bars.
- **Click** its key, its scale or its length to choose another.
- **Drag** a block to move it. The **x** removes it, a right-click also offers to duplicate it, and **+** adds one at the end.
- **Loop** starts again after the last block. Otherwise the last key stays.
- The line shows where the song is. It follows the position of your DAW, also when you jump.
- **Presets** has six ready-made timelines and your own. **Save to a file** writes a `.midifluxprog` file that you can load in another project.

---

## 6. The 19 modules

[Probability](#probability) | [Mutator](#mutator) | [Arpeggiator](#arpeggiator) | [Ratchet & Roll](#ratchet--roll) | [Euclidean Rhythms](#euclidean-rhythms) | [Chord Generator](#chord-generator) | [Scale Quantizer](#scale-quantizer) | [Harmonizer](#harmonizer) | [Transpose](#transpose) | [Chord Follower](#chord-follower) | [Voice Leading](#voice-leading) | [Time Quantizer](#time-quantizer) | [Humanizer](#humanizer) | [MIDI Delay & Cascade](#midi-delay--cascade) | [Filter & Split](#filter--split) | [Mapper](#mapper) | [Invert & Mirror](#invert--mirror) | [MIDI LFO](#midi-lfo) | [Channel Spread](#channel-spread)

### Probability
Lets some notes through and holds others back, varies how hard they are played, and adds quiet ghost notes.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Gate Prob** | 0 % to 100 % | The chance that a note gets through |
| **Min Vel** | 1 to 127 | The softest velocity that Vel Random can give |
| **Max Vel** | 1 to 127 | The hardest velocity that Vel Random can give |
| **Vel Random** | 0 % to 100 % | How much of each velocity is random, between Min Vel and Max Vel. At 0 % notes keep the velocity they were played with |
| **Ghost Chance** | 0 % to 50 % | The chance that a quiet note an octave up or down follows a note |
| **Condition** | Always, 1 of 2, 2 of 4, 1 of 4, 3 of 4 | Lets only certain notes through, counted as they come: every second one, for example |

### Mutator
Changes some of the notes at random: another pitch, an octave jump, or a little late.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Mutate Pitch** | 0 % to 100 % | The chance that a note gets another pitch |
| **Pitch Range** | 1 st to 12 st | The furthest a changed pitch can move, up or down |
| **Octave Jump** | 0 % to 100 % | The chance that a note jumps an octave up or down |
| **Rhythm Slip** | 0 % to 100 % | The chance that a note comes late |
| **Slip Amount** | 0 ms to 100 ms | The latest a note can come |
| **Snap to Scale** | Off, On | Keeps changed notes in the scale |

### Arpeggiator
Plays the keys you hold one after the other, in time.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Mode** | Up, Down, Up/Down, Converge, Diverge, Random, Walk, Chords | The order in which the held keys are played |
| **Rate** | 1/4, 1/8, 1/16, 1/32, 1/8T, 1/16T, 1/8D, 1/16D | The length of a step |
| **Octaves** | 1 oct to 4 oct | How many octaves the pattern climbs through |
| **Gate** | 10 % to 150 % | How long each note sounds, compared with a step. Above 100 % notes overlap |
| **Swing** | 0 % to 75 % | Delays every second step for a shuffled feel |
| **Euclid Hits** | 1 to 16 | How many of the Euclid Steps are played, spread as evenly as possible |
| **Euclid Steps** | 1 to 16 | The length of the rhythm, in steps |
| **Skip Prob** | 0 % to 80 % | The chance that a step stays silent |
| **Mutate** | 0 % to 100 % | The chance that a step plays a neighbouring note of the pattern |
| **Hold / Latch** | Off, Hold | Keeps playing after you let go of the keys |
| **Play Mode** | Key Pressed, DAW Sync | Key Pressed starts with the first key. DAW Sync plays only while your DAW is playing |

### Ratchet & Roll
Turns single notes into quick rolls.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Roll Chance** | 0 % to 100 % | The chance that a note becomes a roll |
| **Repeats** | 2x, 3x, 4x, 6x, 8x, Random | How many notes a roll has |
| **Speed** | 1/16, 1/32, 1/64 | How fast the notes of a roll follow each other |
| **Dynamics** | -50 % to 50 % | Below zero a roll fades out, above zero it gets louder |

### Euclidean Rhythms
Plays the keys you hold in a rhythm whose hits are spread as evenly as possible.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Hits** | 1 to 16 | How many steps are played |
| **Total Steps** | 1 to 16 | The length of the rhythm, in steps |
| **Shift / Rot** | 0 to 15 | Turns the rhythm, so that it starts at another step |
| **Speed** | 1/4, 1/8, 1/16, 1/32 | The length of a step |
| **Gate Length** | 10 % to 100 % | How long each hit sounds, compared with a step |

### Chord Generator
Turns each note into a chord.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Type** | Diatonic Auto, Major, Minor, Dominant 7, Major 7, Minor 7, Sus2, Sus4, Diminished, 9th, Power | The kind of chord. Diatonic Auto builds the chord that fits the current key |
| **Inversion** | Root, 1st, 2nd, 3rd, Random | Which note of the chord is at the bottom |
| **Voicing** | Close, Drop-2, Drop-3, Spread Open | How far apart the notes of the chord are |
| **Strum (ms)** | 0 ms to 100 ms | The time between the notes of the chord, like a guitar strum |
| **Strum Dir** | Up, Down, Alternate, Random | Which end of the chord comes first |
| **Vel Ramp** | -50 % to 50 % | Makes the notes louder or softer along the strum |
| **Drop Note** | 0 % to 50 % | The chance that a note of the chord is left out |

### Scale Quantizer
Moves notes that are outside the scale onto it.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Snap Amount** | 0 % to 100 % | How many of the notes are corrected |
| **Sync Global** | Custom, Global Scale | Global Scale follows the key at the top of the window or the timeline. Custom uses the key and scale of this module |
| **Key** | C, C#, D, D#, E, F, F#, G, G#, A, A#, B | The key of this module's own scale |
| **Scale** | one of 19 | This module's own scale |
| **Direction** | Closest, Up, Down | Where notes outside the scale go: to the closest note, or always up or down |
| **Degree Shift** | -7 steps to 7 steps | Moves every note up or down by steps of the scale |

### Harmonizer
Adds one or two voices to every note.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Voice 1** | Off, Diat 3rd Up, Diat 3rd Dn, Diat 5th Up, Diat 6th Up, +1 Octave, -1 Octave, +7 Semitones | What the first voice plays. Diat follows the scale |
| **Voice 2** | Off, Diat 3rd Up, Diat 3rd Dn, Diat 5th Up, Diat 6th Up, +1 Octave, -1 Octave, +7 Semitones | What the second voice plays. Diat follows the scale |
| **V1 Level** | 10 % to 150 % | How loud the first voice is, compared with the note |
| **V2 Level** | 10 % to 150 % | How loud the second voice is, compared with the note |
| **Prob** | 0 % to 100 % | The chance that a voice joins in |

### Transpose
Moves all notes up or down.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Chromatic** | -36 st to 36 st | Moves notes by semitones |
| **Diatonic** | -14 steps to 14 steps | Moves notes by steps of the scale |
| **Octave** | -3 oct to 3 oct | Moves notes by octaves |
| **Rand Jump** | 0 % to 50 % | The chance that a note jumps further, up or down |
| **Rand Type** | Octave, Fifth, Third, Random | How far such a jump is |

### Chord Follower
Listens to the chords you play in one place and moves all other notes onto them.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Chords From** | Below Split, Channel | Where the chords are played: on the keys below the split, or on a MIDI channel |
| **Split Note** | C-1 to G9 | Keys below this note are chords |
| **Channel** | 1 to 16 | The MIDI channel that chords come from |
| **Move Notes To** | Chord Notes, Chord Scale | Chord Notes allows only the notes of the chord. Chord Scale allows the scale that goes with it |
| **Play Chord** | Off, On | Lets the chord itself be heard as well |
| **Keep Last** | Off, On | Remembers the chord after you let go of it |

### Voice Leading
Puts each note of a new chord close to a note of the chord before, as a pianist would.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Lowest** | C-1 to C8 | The lowest note that chords can use |
| **Highest** | C0 to G9 | The highest note that chords can use |
| **Leave Below** | C-1 to C5 | Notes below this one stay where they are, for a bass line |
| **Start Over** | 0.50 s to 30.00 s | After this long without notes, the next chord is played as it is |

### Time Quantizer
Moves notes onto the beat. Notes can only be delayed, not played early.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Grid** | 1/4, 1/4T, 1/4D, 1/8, 1/8T, 1/8D, 1/16, 1/16T, 1/16D, 1/32, 1/32T, 1/32D, 1/64 | The grid that notes are moved to |
| **Strength** | 0 % to 100 % | How far notes move towards the grid |
| **Swing** | 0 % to 75 % | Delays every second line of the grid for a shuffled feel |
| **Tolerance** | Full Grid, Tight (25ms), Med (50ms), Loose (100ms) | Only notes this close to the grid are moved |

### Humanizer
Makes notes less exact, like a person playing.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Time Jitter** | 0 ms to 100 ms | How much the timing varies |
| **Push / Pull** | -50 ms to 50 ms | Plays everything later. Notes cannot be early, so below zero it only takes away delay |
| **Vel Jitter** | 0 to 60 | How much the velocity varies |
| **Gate Jitter** | 0 % to 100 % | How much the length of notes varies |
| **Groove Feel** | Natural, Loose / Drunk, Laid-Back, Rushing | The character of the timing. Laid-Back is always late, Loose wanders the most |

### MIDI Delay & Cascade
Repeats every note as echoes.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Time** | 1/4, 1/8, 1/16, 1/8D, 1/16D, 1/8T, 1/16T | The time between echoes |
| **Repeats** | 1 to 8 | How many echoes there are |
| **Decay** | 10 % to 200 % | How loud each echo is, compared with the one before. Above 100 % they get louder |
| **Shift / Tap** | -12 st to 12 st | Moves each echo up or down from the one before |
| **Snap Scale** | Off, On | Keeps the echoes in the scale |

### Filter & Split
Lets only notes through that are inside a range.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Channel** | one of 17 | The MIDI channel that gets through |
| **Low Note** | C-1 to G9 | The lowest note that gets through |
| **High Note** | C-1 to G9 | The highest note that gets through |
| **Min Vel** | 1 to 127 | The softest velocity that gets through |
| **Max Vel** | 1 to 127 | The hardest velocity that gets through |
| **Pass CC** | Off, On | Lets controllers through, such as the modulation wheel |
| **Pass PB** | Off, On | Lets pitch bend through |

### Mapper
Reshapes how hard notes are played, and can turn one controller into another.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Vel Curve** | Linear, Compress, Expand, Logarithmic, Exponential, Invert, Random | How the velocity you play becomes the velocity that goes out |
| **Out Min** | 1 to 127 | The velocity at the bottom of the curve |
| **Out Max** | 1 to 127 | The velocity at the top of the curve |
| **CC Remap** | Off, On | Turns one controller into another |
| **CC In** | 0 to 127 | The controller that comes in. Double-click the number to type it |
| **CC Out** | 0 to 127 | The controller that goes out |
| **CC Scale** | -100 % to 100 % | How strongly it is passed on. Below zero it works the other way round |

### Invert & Mirror
Mirrors melodies: up becomes down.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Invert Pitch** | Off, On | Turns the melody upside down around the pivot note |
| **Pivot Note** | C1 to C7 | The note that stays where it is |
| **Scale Snap** | Off, On | Keeps the mirrored notes in the scale |
| **Invert Vel** | Off, On | Makes soft notes loud and loud notes soft |
| **Octave Wrap** | Off, 1 Octave, 2 Octaves, 3 Octaves | Keeps notes within this distance of the pivot note |
| **Gate Scale** | 25 % to 200 % | Makes notes longer or shorter. Shorter notes go by the length of the note before |

### MIDI LFO
Moves a controller up and down by itself.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Target** | CC 1 (Mod), CC 11 (Exp), CC 74 (Cutoff), CC 71 (Reso), CC 10 (Pan), CC 7 (Vol), Pitch Bend | The controller that moves |
| **Sync Mode** | Tempo Synced, Free Rate (Hz) | Follow the tempo, or run at a speed in Hz |
| **Tempo Rate** | 4 Bars, 2 Bars, 1 Bar, 1/2, 1/4, 1/8, 1/16, 1/8T, 1/16T, 1/8D, 1/16D | The length of one wave |
| **Free Rate** | 0.05 Hz to 20.00 Hz | The number of waves in a second |
| **Shape** | Sine, Triangle, Saw Up, Saw Down, Square, Random Steps, Smooth Walk | The shape of the wave |
| **Depth** | 0 % to 100 % | How far the controller moves |
| **Center** | 0 to 127 | The value it moves around |
| **Retrigger** | Free Run, On Note | On Note starts the wave again with every note |

### Channel Spread
Sends notes to several MIDI channels, so that they can play different instruments.

| Control | Values | What it does |
| :--- | :--- | :--- |
| **Mode** | Take Turns, Low to High, Random, Soft to Loud | How a note gets its channel |
| **First Channel** | 1 to 16 | The first channel that is used |
| **Channels** | 1 to 16 | How many channels are used |
| **Controllers** | As They Come, To All | To All sends pedals, wheels and bends to every channel that is used |

---

## 7. Keyboard and notes

<p align="center">
  <img src="docs/images/midiflux_keyboard_monitor.png" alt="Keyboard and notes" width="100%">
</p>

- **Click a key** to play it. The further down you click, the louder it is.
- **The computer's keys** A to L play the white keys, and the row above them the black ones. The small arrows move them by an octave. A thin line below the keys shows where they are.
- **Hold** keeps keys sounding until you click them again, so that you can build a chord. **Release** lets go of all of them.
- Keys light up in sand for notes that come in, and in teal for notes that go out. The dots mark the scale.

The strip above the keyboard names the notes. **Click it** for a piano roll of the last 8 seconds.

<p align="center">
  <img src="docs/images/midiflux_piano_roll.png" alt="The harmonic modules and the piano roll" width="100%">
</p>

### Drag out as MIDI
MidiFlux remembers what it has just played. Drag the **DRAG MIDI** tile into your DAW to drop the last bars as a MIDI clip, lined up with the bars of your song. Click the tile to choose 1, 2, 4, 8 or 16 bars, or to save a `.mid` file.

---

## 8. Presets and projects

- **Find a preset**: click the preset's name and type. On the left, choose all presets, your favourites (marked with a star), the last ones used, your own or one category; the arrows and **Random** stay within that choice. A click or the up and down keys load a preset while the list stays open, so that you can try one after the other. Return, a double-click, Escape or a click outside closes it.
- **File** saves the rack as a new preset or over the current one, deletes presets, and brings back the factory presets.
- **Save to a file** writes a `.midiflux` file that you can give to others or load on another computer.
- **Your DAW's project** keeps everything: the rack, the timeline, controllers, the window's size and the name of the preset.

---

## 9. MIDI learn and automation

### MIDI learn
1. Right-click a control and choose **MIDI learn: move a controller**. A frame marks the control that is waiting.
2. Move a knob, fader or wheel on your controller.

It works for the controls of all modules, their power and routing, the key and scale, and the timeline's switch. The same menu forgets a controller.

### Automation in your DAW
- **For the whole plugin**: Bypass, Root Key, Scale and Scale Sequence on or off.
- **For modules**: the first 12 modules each have a slot with On, Solo, Routing and all of the module's controls. The names in your DAW follow the module, for example `Slot 2 Arpeggiator: Rate`.
- **Which slot is it?** Right-click a control: the menu shows its name in the DAW's list.
- **Moving a module** keeps its slot, so automation moves with it. Removing a module frees its slot, and the next module you add takes the first free one.

---

## 10. Questions and answers

**The Euclidean Rhythms module plays nothing.**
Start your DAW: it follows the song position. The same goes for an Arpeggiator with *Play Mode* on *DAW Sync*.

**My chords don't match the scale I chose.**
The timeline may be on. It then chooses the key, and the boxes at the top are faint.

**A control is faint.**
Another setting switches it off at the moment. *Min Vel* in the Probability module, for example, is used only when *Vel Random* is above 0 %.

**Can MidiFlux play hardware synths?**
Yes. Send the MIDI output of its track to your MIDI interface.

**How do I keep my melody while a module adds to it?**
Put the module second or later and switch it to **Parallel**.

---
*MidiFlux © 2026 mtyas. Built with JUCE 8. All rights reserved.*
