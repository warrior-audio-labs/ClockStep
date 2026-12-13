# ClockStep - Implementation Plan

This plan implements `docs/Module_Specs.md` exactly. That document is the single source of truth for ratios, defaults, tempo hierarchy, phase behaviour, and swing.

## Phase 1: Project Scaffold

1. Create plugin project directory `ClockStep/`.
2. Create `src/plugin.hpp`, `src/plugin.cpp`, `src/ClockStep.cpp`.
3. Create `res/ClockStep.svg` (panel layout, Phase 5).
4. Create `Makefile` following FD16/Tropic conventions.
5. Create `plugin.json`: slug `ClockStep`, brand Warrior Audio Labs, one module `ClockStep`.
6. Verify `make -j4 RACK_DIR="$HOME/Rack-SDK"` compiles with an empty module.

## Phase 2: Quantities and Parameter Registration

1. Enums: `ParamId`, `InputId`, `OutputId`, no lights (`LIGHTS_LEN` = 0).
2. Per-channel params (x8): Ratio, Swing, Run. Ratio quantity is a custom `ParamQuantity` defined out-of-line after the module struct so its display can read the module's per-channel effective tempo and run/source state: display string implements the locked format in `Module_Specs.md` — `<output BPM> BPM (<ratio label>)` (output = effective tempo × ratio factor, no output clamp; 1 decimal below 10 BPM, integer at or above), plus `, no clock` when the selected external source has no valid interval and `, stopped` when globally stopped or channel Run is Off, in that order — with the underlying value remaining the ratio index 0–8 and typed entries parsing the leading number. Effective tempo per channel: own-input derived BPM when that input is connected and has a valid interval, else master tempo (derived Master Clock Input BPM when patched and valid, else BPM knob). Keep `÷`/`×` label strings pending the Phase 10 VoiceOver pronunciation test, with the documented word-string fallback.
3. Master params: Master BPM (snap integer 30–300, unit ` BPM`), Master Run switch.
4. Inputs: Master Clock Input, Channel 2–8 Clock Inputs, Swing CV, Reset, Run.
5. Outputs: Channel 1–8 Clock Outputs.
6. All switch quantities use named labels (Run Off/On) and the nine Run switch quantities are marked non-randomisable. Swing quantities are custom quantities following the Tropic percent convention (underlying raw 0–0.6): they display the knob percent normally, and while Swing CV is patched they display the effective clamped percent from the module's latest sampled Swing CV snapshot; typed entries set the base knob value.

## Phase 3: Module State and Pulse Scheduling DSP

State per channel:

- Divider counter (64-bit int), multiplier state (elapsed seconds since last source edge, predicted interval in raw seconds frozen at the edge, next subdivision index), last measured source interval (float seconds, 0 = unmeasured), swing pulse parity (bool, next scheduled pulse delayed or not; flips per scheduled pulse including while channel Run is Off, reset only by Reset/module reset/load), pending delayed pulse queue per channel (scheduled order, each entry seconds remaining until its frozen fire time, plus pulse width handled by a pulse timer of 5 ms), output pulse timer (float seconds remaining of the current 5 ms pulse).

Global state:

- Internal BPM clock phase (double accumulator in beats); per source (master and each channel's own input): last edge time, last measured interval, held derived BPM, valid while age since last edge is at most twice the last interval (gap intervals longer than twice the previous interval discarded, edge records time only).
- Run state from switch/input; edge detection for all clock inputs and the Reset input via Rack's standard `SchmittTrigger` class with default thresholds. Latest sampled Swing CV voltage snapshot (for the effective swing display).
- Time accumulation: `timeSinceLastMasterPulse` and per-channel `timeSinceLastSourcePulse` counters in seconds, reset at each relevant source edge, mirroring the Tracker Seq measured-step pattern.

`process()` order:

1. Sample global Run (switch, overridden by connected Run input level) and Reset edge, before everything else. Tie-breaks: Reset clears state (counters, phases, parity, pending queues, active pulse) before any same-sample source edge is processed as the first post-Reset pulse; if Run is stopped this sample, pending timers do not advance or fire. While globally stopped, still consume Schmitt edge detectors each sample but discard edges: no counting, no elapsed advance, no pending countdown, no derived-timestamp updates.
2. Advance the internal BPM clock phase when running and the Master Clock Input is not driving master-following channels. When the Master Clock Input is patched, master-following dividers count its actual edges instead of generated pulses, keeping phase-locked alignment with the external clock.
3. For each channel, select its source: own input if connected, else master source (Master Clock Input edges when patched, else internal BPM pulses).
4. On a source edge for a channel: divider channels emit when `counter % divisor == 0` then increment, with the counter preserved literally across ratio changes (new divisor applied from the next pulse, no realignment) and retained frozen while the channel is in multiplier mode; multiplier channels emit the first subdivision immediately, reset elapsed time and subdivision index, and freeze the predicted interval (just-completed raw interval when valid, otherwise the fallback period). Each following sample, multiplier subdivisions fire by phase threshold (elapsed reaching the group's fractions of the predicted interval: ×2 1/2; ×3 1/3, 2/3; ×4 1/4, 1/2, 3/4), discarding any old-group remainder when the next edge wins, including a same-sample boundary coincidence. Source patch/unpatch and leaving multiplier mode cancel pending subdivisions and reset elapsed/index. Source changes never reset divider counters; only Reset/module reset zero them.
5. Swing: at each pulse's scheduling moment (divider edge emission, multiplier first pulse at the edge, later subdivisions at their phase threshold), sample swing knob/CV, compute output period as effective source period (raw valid interval otherwise fallback/knob period) times the ratio factor (divisor or 1/multiplier), and if parity marks this pulse delayed, enqueue it with frozen delay effectiveSwing × outputPeriod. Parity flips per scheduled pulse including while channel Run is Off. Queued pulses fire at their frozen times in scheduled order regardless of tempo/ratio/mode/source/swing changes, except global-stop freeze, due-while-channel-off drop, and Reset cancellation, per `Module_Specs.md`.
6. Per-channel Run Off drops scheduled pulses due while off but counters and subdivision timers keep advancing; turning a channel off mid-pulse cancels its active 5 ms pulse remainder. Global Run stopped freezes phase accumulation, counters, subdivision phase, and pending (not-yet-fired) timers entirely, preserved exactly with no catch-up burst on resume; outputs stay low, and any active 5 ms pulse remainder is cancelled at the stop.
7. Pulse timers emit fixed 5 ms, 10 V pulses on outputs, firing queued swing-delayed pulses in scheduled order in this step (a pulse falling due while its channel is Off this sample is dropped here instead). Sanitize all CV/button param reads used in scheduling.

## Phase 4: Tempo Derivation

- Master Clock Input edges: each rising edge is one beat. Implement the locked validity state machine in `Module_Specs.md`: first edge records time only; derived BPM = clamp(60 / intervalSeconds, 30, 300) held from the last valid interval; valid while age since the last edge is at most twice the last interval; gap intervals longer than twice the previous interval are discarded (edge re-records time only). The clamp applies to the derived value for display and fallback; divider counting stays edge-driven regardless. Multiplier subdivision spacing and swing output period use the raw measured interval in seconds while valid, and the fallback period `60 / effective fallback BPM` while invalid. A patched-but-silent clock never free-runs dividers from the knob; only display/fallback uses fall back after the validity window.
- Per-channel own inputs derive their BPM the same way from their own edges, for that channel's multiplier timing and ratio display, falling through to master tempo when patched with no valid interval.
- Internal BPM clock: phase accumulator at BPM/60 beats per second, emitting one beat pulse per whole beat when the Master Clock Input is unpatched. Phase starts at 0 on load (first beat one full period later), freezes while Master is patched and resumes from the frozen fraction on unpatch, zeroes on Reset/module reset, and preserves its beat fraction across BPM knob changes.

## Phase 5: Widget and Panel Layout

1. `ClockStepWidget` with screws at four corners.
2. Eight channel rows top-to-bottom, each: Clock Input jack (Channel 1 jack is Master Clock Input, placed in row 1), Ratio knob, Swing knob, Run switch, Clock Output jack, with channel numbers at row starts.
3. Master section after the channel rows as one horizontal row under a `Master` heading: BPM knob, Swing CV input, Reset input, Run switch, Run input.
4. Widget add order is the tab order in `Module_Specs.md`: channels complete per row, then master section in the order BPM, Swing CV Input, Reset Input, Run switch, Run Input. Enum order is exactly as locked in `Module_Specs.md` (per-channel Ratio/Swing/Run ×8 then BPM/Run; Master then Channel 2–8 clock inputs then Swing CV/Reset/Run; Channel 1–8 outputs).
5. Panel: eight rows plus master row at standard control sizes and at least 2 mm clear between footprints, target approximately 18 HP wide at standard 3U height. Prove the row pitch in this phase; if nine rows cannot fit 3U height at standard sizes, use the documented fallback (master section as a right-hand vertical column) and record the arrangement. SVG coordinates must match code positions. Grow to the next whole HP rather than shrinking controls, and record final exact HP in `Module_Specs.md` and `README.md` after drawing.

## Phase 6: Context Menu

Standard Rack menu items only:

1. Reset module to defaults (with `history::ModuleChange` undo wrapping following FD16 pattern)

Rack's built-in Preset menu handles full-module user presets. There are no custom preset or tempo menus.

## Phase 7: JSON Save/Load and Reset

- No custom `dataToJson()` state is required: all persistent settings are parameters saved by Rack automatically. Divider counters, phases, and derived tempos are runtime-only by design. Override `dataFromJson()` anyway (saving no custom state) so that patch load and Rack preset application to a live module both clear runtime state per the lifecycle matrix in `Module_Specs.md`.
- `onReset()` behaviour comes from Rack's default parameter reset (all locked defaults) plus clearing all runtime state in an `onReset` override that calls the base implementation first: counters, multiplier elapsed/index, swing parity, pending delayed queues, active pulses, measured intervals and derived validity with edge timestamps, and internal clock phase.

## Phase 8: Debug and Stability Sweep

- No audio-thread allocations. Scheduling uses only fixed per-channel scalar state and timers.
- All CV, button, and param reads sanitized before use in scheduling decisions; ratio indices, swing amounts, and BPM values clamped at every read point.
- Pulse timers cannot go negative or fire bursts after long stops: pending timers (swing-delayed waiting to fire, multiplier subdivision phase) freeze while globally stopped and resume exactly on Run with no catch-up burst. The active 5 ms output pulse timer is the exception: on a global stop (or per-channel Run Off) mid-pulse, the output goes low at once and the remaining pulse width is discarded, never refired on resume.
- Multiplier scheduling with unmeasured intervals (first pulse, source switches, tempo jumps) falls back to the master period and can never divide by zero or schedule in the past.
- Swing delay scheduling uses the output period measured at schedule time and a fixed 5 ms width, so delayed pulses can never merge into longer gates.

## Phase 9: Accessibility Review

- Ratio displays read output BPM first with ratio in parentheses, updating with tempo source changes, so VoiceOver users always hear the resulting tempo.
- Every channel's controls are contiguous in tab order with explicit Channel N names; the master section follows as one group.
- Run switches and inputs are named standard params/ports at global and per-channel level, all MIDI-mappable, so every channel can also be controlled from ConFlyp or MIDI without patching.
- No lights, meters, or visual-only state exist in this module.

## Phase 10: Compile and Test Build

1. `make -j4 RACK_DIR="$HOME/Rack-SDK"` - verify clean compile.
2. `make dist RACK_DIR="$HOME/Rack-SDK"` - create test build.
3. Package and install only with user permission. No build number in test-build filenames.

## Estimated Counts

- Parameters: per-channel 3 × 8 = 24, master 2 (BPM, Run). Total 26.
- Inputs: clock inputs 8, Swing CV 1, Reset 1, Run 1. Total 11.
- Outputs: 8. Lights: 0.

## Files to Create

- `ClockStep/src/ClockStep.cpp` - module logic + widget
- `ClockStep/src/plugin.cpp` - plugin entry
- `ClockStep/src/plugin.hpp` - plugin header
- `ClockStep/res/ClockStep.svg` - panel layout
- `ClockStep/Makefile` - build file
- `ClockStep/plugin.json` - plugin manifest

## Testing Checklist

- [ ] Module loads in VCV Rack without errors with locked defaults (ratios ÷1, ÷2, ÷3, ÷4, ÷6, ÷8, ×2, ×3; swing 0%; BPM 120; all Run On)
- [ ] With nothing patched, Channel 1 outputs the master clock at the BPM knob rate and other channels divide/multiply from it
- [ ] Ratio displays read computed BPM with ratio in parentheses and update when the BPM knob or patched tempo changes
- [ ] Patching a faster or slower clock into Master Clock Input overrides the knob for master-following channels; unpatching falls back to the knob
- [ ] Patching Channel 3's own input overrides only Channel 3; other channels still follow the master
- [ ] Dividers emit on the first source pulse after load and Reset, then every nth pulse, aligned across channels
- [ ] Multipliers emit evenly subdivided pulses across measured intervals, including ×2 and ×3 defaults, with master-period fallback before a first interval
- [ ] Swing delays every second pulse in each channel stream by the specified amount, Swing CV adds globally within clamp, pulse width stays 5 ms
- [ ] Per-channel Run Off silences only that output while its counter keeps counting and re-enters in phase
- [ ] Global Run switch and patched Run input freeze and resume all timing without catch-up bursts; Reset realigns all counters and phases to the next pulse
- [ ] Counters survive tempo source changes without resetting; only Reset and module reset zero them
- [ ] Patch reload restarts counters at zero with first-pulse alignment; module reset restores all defaults
- [ ] Ratio changed mid-count keeps the literal preserved counter (for example counter 5 from ÷2 to ÷3 emits on the second following pulse); divider-to-multiplier-to-divider switches retain the frozen counter
- [ ] Source patch/unpatch mid-multiplier-group cancels pending subdivisions, preserves counter/parity/swing queue, and the first group on the new source uses fallback prediction
- [ ] Run off/on re-entry keeps swing parity phase, including a pending delayed pulse falling due while off (dropped) versus re-enabled before due (fires)
- [ ] Reset while globally stopped clears state and stays silent until Run; stop mid-active-pulse cancels the pulse remainder with no refire on resume
- [ ] Pending swing-delayed pulse scheduled before a global stop fires after resume at its remaining delay, with no catch-up burst
- [ ] Ratio displays at extremes: 3.8 BPM (÷8 from 30), 1200 BPM (×4 from 300), `, no clock` suffix with stale external clock, `, stopped` suffix with Master Run Input low and with channel Run Off, VoiceOver pronunciation of `÷`/`×` verified (word-string fallback if needed)
- [ ] First internal beat arrives one full period after load (0.5 s at 120 BPM); Master patch freezes internal phase and unpatch resumes the fraction; BPM change mid-beat preserves the fraction
- [ ] Derived tempo falls back after age exceeds twice the last interval; first edge after a long silence discards the gap interval and re-measures at the following edge; patched-but-silent dividers never free-run from the knob
- [ ] Swing quantity displays effective percent with a static Swing CV offset patched and knob percent with CV unpatched
- [ ] RackAccess tabs in locked order and reads BPM-first ratio displays (focused-and-waiting versus tab-away-and-back re-query both tested and the observed pull-only behaviour recorded), named ratio steps, swing percents, and Run states
- [ ] MIDI-Map can map all parameters and ConFlyp can target all parameters by name
