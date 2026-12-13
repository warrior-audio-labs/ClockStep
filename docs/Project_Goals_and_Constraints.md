# ClockStep - Project Goals and Constraints

## Goals

1. **RackAccess compatibility is first and foremost.** Every design decision must work with VoiceOver and standard Rack keyboard navigation.
2. **Accessibility, stability, reliability, and cross-machine compatibility** are required for every feature.
3. **Do not make changes that reduce accessibility, stability, or cross-machine compatibility.**
4. **Standard VCV widgets, params, ports, and menus only.** No custom widgets, no hidden gestures, no mouse-only interactions.
5. **Give params, ports, and menu items clear, specific names**, with real-unit readouts wherever a meaningful unit exists. Ratio knobs display the resulting BPM first, with the ratio in parentheses.
6. **Group related controls sensibly.** Keep functional groups contiguous in both panel layout and RackAccess tab order: eight channel rows, then the master section.
7. **Each module is a separate VCV plugin/module package.** ClockStep is its own package (Warrior Audio Labs, ClockStep).
8. **Test builds: no build number in filename.** Do not package/install without user permission.
9. **No build is in progress until the user requests it.** These documents are the locked build specification.

## Constraints

- **No mouse-only or hidden-gesture-only interactions** for important actions.
- **No custom control widgets.** Use CKSS, RoundBlackKnob, RoundBlackSnapKnob, and PJ301MPort.
- **All params must be MIDI-mappable** via standard Rack MIDI-Map and ConFlyp-compatible.
- **JSON save/load** for all persistent settings. Divider counters, multiplier phases, and derived tempo are runtime state and intentionally restart from zero on patch load.
- **Module reset behavior** (Reset module to defaults / Initialize, distinct from the Reset Input) must restore locked defaults consistently.
- **No audio-thread allocations.** Pulse scheduling uses fixed per-channel state and timers only.
- **Patch compatibility for future changes:** new params and inputs in later revisions must be appended at the end of their enums.
- **Deterministic phase behaviour:** dividers align on the first pulse after load or Reset, and tempo source changes never reset counters. Only Reset and module reset return counters to zero.

## Architecture Summary

- Eight channels, each: Clock Input, Ratio selector (÷8–×4), Swing (0–60%), Run switch, Clock Output (5 ms pulses).
- Master tempo hierarchy: internal BPM knob clock by default; Master Clock Input (Channel 1) derived tempo overrides the knob for master-following channels while patched; each other channel's own patched input overrides the master for that channel alone.
- Global Reset input and Run switch/input in the master section. Run freezing preserves counters and pending subdivisions without catch-up bursts.
- Outputs are trigger pulses only. There is no audio, pitch, or gate-length output, and no lights.

## What ClockStep Is Not

- Not a sequencer: it produces clocks only, with no patterns, steps, or note data
- Not a tempo-synced effects processor: tempo-derived subdivisions here are clock pulses, unlike Crossfire where derived BPM drives delay and stutter timing
- Not a replacement for Tropic Step, Tropic Raine, or Tracker Seq transport clocks. Those modules generate and follow their own clocks; ClockStep is a standalone clock utility that can also feed them

## Alignment with Tropic Step and Tropic Raine

- Swing uses the same 0–60% amount scale and display convention as the Tropic sequencers, so swing reads identically across the suite
- Internal BPM generation follows the Tropic internal-clock model adapted to beat pulses: a phase accumulator at the Master BPM knob rate emits one beat pulse per whole beat when no Master Clock Input is patched
- Run input follows the established level-gate convention, extended with a panel Run switch as in Tracker Seq

## Alignment with Crossfire

- Tempo Clock Input behaviour follows the suite tempo rule: a held derived BPM (60 / last interval, clamped 30–300) overrides the fallback tempo while its age is at most twice the last measured interval, then falls back cleanly; gap intervals longer than twice the previous interval are discarded
- Ratio displays follow the suite's real-unit rule: the musically meaningful value (output BPM) is read first, with the selector ratio in parentheses
- Panel width follows functionality without shrinking controls; final exact HP is recorded after the SVG layout is drawn
