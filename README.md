# ASTRAL CATHEDRAL

Native VIBE FM firmware for the VIBE Box Challenge.

- Firmware id: `astral-cathedral`
- Version: 0.5.2
- Author: GetWrekt1
- Licence: GPL-3.0

ASTRAL CATHEDRAL is a 29-stop additive pipe organ with three divisions (Great, Swell, Pedal), nine factory registrations, six rooms, optional audio inputs and a 16-step clockwork pulse. The pulse has no separate synth. It triggers the same additive organ voices as the keyboard, through the current stops, couplers, registration and room.

**Demo video:**

https://github.com/user-attachments/assets/90515c05-26fb-416f-b6f3-5fa17b3505b0

Download: [design/demo.mp4](design/demo.mp4)

## Quick Start

1. Obtain `build/astral-cathedral.zip` from the build step below or from the release page.
2. Drop the zip onto the VIBE FM VST 0.9.1 window, or open `build/astral-cathedral.wasm` in the VIBE FM emulator. The console starts on SOUND with the ASTRAL registration.
3. Play the keys. Pads 1 to 8 load factory registrations on SOUND, TONE, ROOM, INPUT and SAVE. Pads 9 to 16 load user slots. On PULSE, pads 1 to 16 toggle the 16 steps.
4. Use K1 to K6 or the screen tabs to open SOUND, TONE, ROOM, PULSE, INPUT and SAVE.
5. Turn encoders 1 to 4, or drag the four value plates. Tap a value plate to open its edit sheet.
6. Press PLAY on PULSE to run the clockwork pulse at the internal tempo. When the host sends transport, the pulse follows host tempo and beat instead.
7. Press IN ON on INPUT only when audio inputs are wanted. Inputs are off on every start and load.
8. Select a user slot on SAVE and press F2 to store it. The current state also autosaves to `current.cfg`.

## Sound

- MIDI note velocity changes pipe attack speed and the chiff burst. Sustain loudness stays even across the keyboard.
- Pulse steps use shorter attack and release times and a stronger chiff, and feed 45 percent of their sound to the room so they sit forward of held chords.
- Strong player and pulse note-ons briefly duck the wet room return. Depth follows Room Mix and room size.
- The wet room return passes a slow stereo chorus.
- The ASTRAL room adds a quiet octave-up shimmer that fades out when another room is selected. The other five rooms have no shimmer.
- Bass below 115 Hz is summed to mono on the output.
- The master output uses a gentle bus compressor, smooth saturation and a final safety clamp.

## Console

The 480 x 320 display uses six pages. The header shows the division, pattern, on-screen key range (for example KEYS:C3-C5), registration name, a 16-pipe facade driven by active pipes and stereo peaks, a status lamp, and short toasts for confirmations.

- SOUND: division chips, coupler tabs, a 2 x 2 stop grid, and four value plates (Swell, Chiff, Wind, Trem).
- TONE: live 2-pole low-pass response curve, pipe speech envelope with chiff, and four value plates (Brilliance, Attack, Release, Tune).
- ROOM: six room cards with RT60 and a live impulse preview with predelay gap, early reflections and decay curve. Value plates: Space, Room Mix, Decay, Predelay.
- PULSE: 2 x 8 step grid with note names and pitch bars. Value plates: Pulse Tempo, Pulse Level, Pulse Tone, Pulse Swing.
- INPUT: input switch, LINE and MIC buttons, input status, and four value plates (IN 1, IN 2, Wind Layer, Input Send).
- SAVE: 2 x 3 piston plates per page, nine factory slots (tag FAC) and eight user slots (U1 to U8, tag USR).

Pulse Tone limits the voicing of pulse notes: 0 to 33 uses soft flutes and foundations, 34 to 66 uses manual foundations, and 67 to 100 uses the full registration including mixtures and reeds. Bass steps use pedal stops when they are available, otherwise they fall back to the manual.

## Controls

### Global

- K1 to K6 or the on-screen tabs select SOUND, TONE, ROOM, PULSE, INPUT, SAVE.
- A selects the division on SOUND and the room on ROOM.
- B selects the next factory registration.
- DATA selects the next pulse pattern.
- OCT- and OCT+ shift the on-screen keyboard by one octave. The keyboard covers two octaves from C2-C4 up to C9-G9 at the top limit. The current range is always shown in the header as KEYS, and a KEYS toast appears on each octave change.
- Encoders 1 to 4 edit the four value plates on the current page.
- Value plates: drag horizontally for direct edit, or tap a plate to open the value sheet with slider, minus, plus, RESET and DONE.
- HOME opens the controls overview for the current page. RETURN closes an open sheet or returns to SOUND.
- PLAY and STOP operate the pulse when the host sends no transport. With host transport the pulse follows the host.
- Pads on PULSE toggle steps 1 to 16. On the other pages pads 1 to 8 load factory registrations and pads 9 to 16 load user slots.
- FOCUS: hold DATA or ENTER for 0.6 s. DATA moves through tabs, value encoders and soft keys. All registered on-screen controls also accept direct clicks and taps.

### SOUND

- Division chips: GREAT, SWELL, PEDAL. Tap a chip or turn A.
- Coupler tabs: SW>GR, GR>PD, SW>PD, 16', 4'. Tap a tab to toggle it.
- Stop grid: 2 x 2 stops per page. Tap a stop to toggle it. F1 PREV, F2 NEXT pages.
- F3 RESET reloads the selected factory registration. F4 LOAD and F5 SAVE open SAVE. F6 HELP opens the overview.

### TONE

- Values: Brilliance, Attack, Release, Tune.
- F1 DARK, F2 CLASSIC, F3 BRIGHT, F4 AIR set tone presets. F5 RESET restores defaults. F6 HELP opens the overview.

### ROOM

- Cards: TEMPLE, NAVE, CHAPEL, ROOM, STUDIO, ASTRAL. Tap a card or turn A.
- Values: Space, Room Mix, Decay, Predelay.
- F1 ROOM-, F2 ROOM+, F3 ASTRAL, F4 RESET. F6 HELP opens the overview.

### PULSE

- Grid: 2 x 8 steps. Tap a cell or a pad to toggle a step.
- Values: Pulse Tempo, Pulse Level, Pulse Tone, Pulse Swing.
- Patterns: ASTRAL, PIPE 8, PIPE 16, DOTTED, ARP UP, ARP DOWN, PEDAL, SPARSE.
- F1 PLAY, F2 STOP, F3 CLEAR, F4 PATTERN list, F5 RESET, F6 HELP.

### INPUT

- Tap the INPUT switch, or use F1 IN ON and F2 IN OFF. The firmware asks the host for audio input only when it is switched on.
- Tap LINE or MIC, or use F3 and F4.
- Values: IN 1, IN 2, Wind Layer (off by default), Input Send.
- F6 HELP opens the overview.

### SAVE

- 2 x 3 piston plates per page. F5 PREV and F6 NEXT turn pages.
- Tap a plate to select it. F1 LOAD, F2 SAVE, F3 DELETE (confirm sheet), F4 UNDO.
- Factory slots can be loaded but not overwritten or deleted. User slots U1 to U8 accept save and delete.
- Saved records use version 5 with a checksum. Loading a record never restores the input switch in the ON state.

## MIDI and pedals

| Input | Function |
|---|---|
| MIDI notes | Play the organ |
| CC1 | Tremulant depth, 0 to 127 |
| CC11 | Swell expression, 0 to 127 |
| CC64 | Sustain, 64 to 127 holds notes, 0 to 63 releases them |
| Sustain pedal switch | Same as CC64 |
| Expression pedal | Swell level |
| Host transport | Pulse follows host tempo and beat while the host plays |

## Build

From the SDK folder `vibe-fm-sdk`:

```sh
sh tools/build.sh ../astral-cathedral
python tools/emulator.py
```

The build writes `build/astral-cathedral.wasm`, `.json`, `.png` and `.zip`. The zip contains the wasm, manifest card and icon at the archive root, ready to drop onto the VIBE FM VST window.

Tested in the VIBE FM browser emulator and VIBE FM VST 0.9.1 at 44.1, 48 and 96 kHz.

## Licence

GPL-3.0. See `LICENSE`.

The organ engine, room model and stop data are based on the Draculos GPL-3.0 cathedral organ engine. The host interface uses the VIBE FM SDK (Apache-2.0). SDK licence, font licence and notices are in `third_party/vibe-sdk/`.

No reference to any film, composer or soundtrack is part of this product, its name, presets, copy or icon.
