# Changelog

## 0.5.2 (2026-12-27)

- MIDI note velocity now shapes pipe attack speed and chiff burst only; sustain level stays even.
- Pulse voices use shorter attack and release envelopes, a stronger chiff and a 45 percent room send.
- Strong player and pulse note-ons now duck the wet room return, scaled by Room Mix and room size.
- Added a slow stereo chorus on the wet room return.
- Added an octave-up shimmer in the ASTRAL room only, with a smooth fade when leaving the room.
- Bass below 115 Hz is summed to mono on the output.
- Replaced the hard limiter curve with a gentle bus compressor and warm saturation, with NaN flush and final clamp.
- Header pipe facade flashes briefly on strong player and pulse hits.

## 0.5.1 (2026-12-26)

- Cleaned source headers and comments.
- Rewrote README as a plain manual with Quick Start, Controls, MIDI and pedals, Build and Licence sections.
- Added an on-screen key range readout in the header (KEYS:C3-C5 and so on) plus a KEYS toast when OCT- or OCT+ changes the octave.
- Toast placement now measures the full header line width, including the KEYS range.
- Replaced `design/screen-sound.png` and `design/screen-pulse.png` with v0.5.1 captures.
- Added `fmhub.json` and the square hub card image at `design/card.png`.

## 0.5.0 (2026-12-26)

- Rebuilt the 480 x 320 interface as the warm Cathedral Console: ebony, walnut and aged brass palette with circular porcelain drawstop knobs, tappable division chips and coupler tabs.
- Added shared UI primitives in `ac_ui.h` / `ac_ui.c` and shared clickable rectangles for draw and touch.
- Added header nameplate, live 16-pipe facade from active pipes and stereo peaks, status lamp and compact toasts that fit the header gap.
- Added TONE voicing bench: live 2-pole LPF response curve, pipe speech envelope with chiff spike and tune bar, DARK / CLASSIC / BRIGHT / AIR presets.
- Added ROOM chamber cards with scaled RT60 and live impulse preview with predelay gap, early reflections and decay curve.
- Added PULSE step pitch bars, note names and clock markers on real organ voices; pattern list sheet.
- Added INPUT walnut switch card, LINE / MIC buttons and dB meters; SAVE now shows 2 x 3 piston plates per page with name fitting and FAC / USR tags.
- Added direct drag and tap editing on the four value plates with value sheet, and a 40-frame warm boot intro.
- Fixed modal pattern touch bounds, save slot label overlap, pulse header status spacing and BPM value spacing.

## 0.4.7 (2026-12-26)

- Replaced the separate pulse flute synth with a pure-event clockwork sequencer that triggers the real organ engine through reserved pulse voices.
- Added source-tagged voices (12 player, 4 pulse), MAXPIPE 24, organ pulse tone filtering and pulse level scaling, pulse pedal fallback.
- Removed 16 ft Double Geigen from default Astral, added registration trim normalization for all 9 presets.
- Added room send 160 Hz high-pass, early reflection 90 Hz high-pass, 8 kHz anti-alias low-pass; lowered Astral room wet to 92 and bumped save record to version 5.
- Softer stereo chest split, linear-interpolated sine lookup, higher partial frequency cap, tighter master DC blocker.
- Disabled default stage registration and removed stage manifest entry for standard device readability.

## 0.4.6 (2026-12-26)

- Fixed silent Swell-only registrations: Strings & Celeste and Horn & Strings now set CP_SW_GR so manual notes reach the Swell division.

## 0.4.5 (2026-12-26)

- Fixed notes below MIDI 48 going silent on registrations without pedal stops or pedal couplers; voice no longer stays active with zero pipes.
- Fixed chiff envelope bouncing at full level and hard-cutting; decays smoothly with rate-scaled coefficient and clean release.
- Removed Swell filter state reset on swell changes and added per-sample swell gain smoothing.
- Folded extreme pipe pitches by octaves in init_pipe, preventing note_inc out-of-bounds reads on 32 ft and coupler ranges.
- Pulse and wind now use true left and right channels in both dry mix and room send.
- Modal value sheet DONE is a real shared hit rectangle and closes on tap.
- Pulse step toggling preserves hidden note values; stage drag records one undo step; init load does not mark state dirty; header and toast no longer collide; blower follows wind_scale and fades in only while pipes speak; stage voice mask covers 12 voices and stereo meters read per-channel peaks.
- FOCUS click support restored via touch-first handling plus modal FOCUS controls; pattern and room names deduplicated; room diffuser lengths scale with sample rate.

## 0.4.4 (2026-12-20)

- Master parameter floor raised to 10 percent so a saved or accidental Master 0 cannot silence the organ; restored values are clamped on load.
- Fixed Swell Mixture V rank count: stop struct now has five mixture footages and the fifth pipe is defined, removing an out-of-bounds footage read.

## 0.4.3 (2026-12-20)

- Save record bumped to version 4 so old persisted pattern selection resets to the ASTRAL default instead of restoring SPARSE.
- Eliminated per-block gain truncation in the pipe renderer. Gain now reaches the exact target at block boundaries, removing a faint zipper/crackle source on envelopes.
- Raised organ voice count from 8 to 12 and pulse voice pool from 6 to 12 to avoid abrupt voice stealing on dense chords or fast patterns.

## 0.4.2 (2026-12-20)

- Fixed stuck pulse flute: the envelope no longer loops between attack and decay; voices release naturally when the pulse stops or transport pauses.
- Replaced the default pulse pattern with ASTRAL, an original A minor clockwork ostinato with bass A2/G2 and rising arpeggio.
- Added low-octave flute steps (values 10 to 15) for composed bass lines in pulse patterns.

## 0.4.1 (2026-12-20)

- Removed the drum-like tick and pluck synth from the clockwork pulse.
- Pulse steps are now soft organ-pipe flute voices: stopped flute clock tone and open flute pattern notes, no noise burst or plucked transient.
- Renamed the first two patterns to PIPE 8 and PIPE 16.

## 0.4.0 (2026-12-20)

- Bumped save record to version 3. Input is never restored in the ON state from a saved record or user slot, so microphone hiss cannot return on load.
- Fixed stale input and wind values from older saves; default wind layer stays 0.
- Reduced blower noise injection and narrowed the idle noise floor.
- Brighter tone filter default and range (brilliance default 60, cutoff mapping 12000 to 31000).
- Rebalanced mixtures and upperwork: higher mixture priority and level, Octave Quint and Super Octave lifted, ASTRAL registration uses clearer upperwork instead of stacked soft 8 ft stops.
- Build version shown in the boot intro and firmware card.

## 0.3.0 (2026-12-20)

- Added skippable boot intro, live voice meter in the header, input page instructions and live input meters with waiting state.
- Added LED feedback for K keys, F keys, PLAY/STOP and pads; fixed pad mapping for user slots.
- Added interactive stage value slabs with drag and wheel; pipes follow active voices.
- Added sustain and expression pedal support plus MIDI CC64, CC11 and CC1 mappings.
- Added parameter help texts and the Vibe-only feature table in README.

## 0.2.0 (2026-12-20)

- Gate IN 1 and IN 2 audio on the INPUT switch; clear queued input room send when off.
- Re-enabled optional stage and restored the stage manifest entry.
- Replaced the wind layer default with off.

## 0.1.0 (2026-12-20)

- Initial native firmware: Draculos organ port, ASTRAL room, clockwork pulse, input path, full 480 x 320 console, save slots and stage.
