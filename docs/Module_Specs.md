# ClockStep - Module Specifications

## Module Identity

- **Plugin:** ClockStep
- **Brand:** Warrior Audio Labs
- **Module slug:** ClockStep
- **Model:** ClockStep
- **Panel size and layout (locked arrangement, builder-proved grid):** Standard 3U height, target approximately 18 HP wide as a starting point only. Eight channel rows top-to-bottom (Channels 1–8), each row left-to-right Clock Input jack (Channel 1's jack labelled `Master Clock Input`), Ratio knob, Swing knob, Run switch, Clock Output jack, with channel numbers at each row start. Master section as one horizontal row below the channel rows, left-to-right BPM knob, Swing CV Input, Reset Input, Run switch, Run Input, under a `Master` heading. Standard widget sizes only, at least 2 mm clear between footprints, four corner screws. The builder proves the row pitch at standard sizes in Phase 5; if nine rows cannot fit standard 3U height, the master section moves to a vertical column on the right (BPM, Swing CV, Reset, Run switch, Run Input top-to-bottom) instead, since width growth cannot fix height. Either way the panel grows to the next whole HP rather than shrinking controls, and the final exact HP (and arrangement if the fallback is used) is recorded in this document and the README after the SVG layout is drawn. Exact coordinates and label positions are the builder's Phase 5 invention within these rules. As built (2026-12-09): the primary arrangement fits — eight channel rows plus the master row at standard sizes — so the panel is exactly **18 HP** wide (270 px in widget units, 380 px / 3U high) and the right-column fallback is not used.
- **Status:** Implemented and compiled 2026-12-09 from these specs (debug build in project folder, sweeps passed). Not yet packaged/installed pending user go-ahead.

## Channels

Eight channels. Channel 1's input is the Master Clock Input. Every channel has the same control set:

- Clock input (jacks 1–8; jack 1 is Master Clock Input)
- Ratio selector knob (9 snapped positions)
- Swing knob (0–60%)
- Run switch (Off/On, default On)
- Clock output (fixed 5 ms trigger pulses)

## Parameter IDs

Real-unit readouts are used wherever a meaningful unit exists.

### Per-Channel Parameters (repeated for channels 1-8)

| Param ID | Type | Range (displayed) | Default | Name | Description |
|---|---|---|---|---|---|
| `CH_X_RATIO_PARAM` | RoundBlackSnapKnob | Ratio steps (see below), displayed as output BPM with ratio | Per-channel staggered defaults | Channel X Ratio | Division or multiplication selector for this channel |
| `CH_X_SWING_PARAM` | RoundBlackKnob | 0% to 60% | 0% | Channel X Swing | Delay amount for every second output pulse |
| `CH_X_RUN_PARAM` | CKSS | Off / On | On | Channel X Run | Enable this channel's output. Off silences the output while its counter keeps counting |

Ratio selector positions (index 0–8): ÷8, ÷6, ÷4, ÷3, ÷2, ÷1, ×2, ×3, ×4.

Ratio display (locked): the quantity displays the channel's **effective output BPM first**, followed by the ratio in parentheses, for example `60 BPM (÷2)` at a 120 BPM master tempo, with optional suffixes below. Effective tempo follows the locked priority: the channel's own derived BPM when its input is patched and valid, otherwise master tempo (valid derived Master Clock Input BPM when patched, otherwise the BPM knob). Output BPM is that effective tempo multiplied by the ratio factor, with no additional output clamp (×4 from 300 BPM displays up to 1200 BPM). Precision: below 10 BPM the value displays to 1 decimal place (÷8 from 30 BPM displays `3.8 BPM (÷8)`); at or above 10 BPM it displays as an integer. Rounding is display-only. Suffixes appended after the parenthesised ratio, in this order: `, no clock` when the channel's selected source is external (own patched input, or Master for master-following channels) and that source currently has no valid interval (the rate shown is then the fallback tempo), and `, stopped` when the module is globally stopped or the channel's Run is Off (the rate shown is then the would-be tempo). Both may appear together. The `÷`/`×` label characters are locked pending the Phase 10 VoiceOver pronunciation test; if VoiceOver does not speak them intelligibly, the strings change to words (`divided by <n>`, `times <n>`) as a string-only build-time correction. Typed display entries parse the leading number and ignore suffix text. The display updates whenever tempo source, validity, Run state, or the BPM knob changes. Underlying param values are the ratio indices 0–8. Known limitation: because only the rounded output BPM is spoken, the exact source BPM cannot be recovered for large divisions.

### Master Parameters

| Param ID | Type | Range (displayed) | Default | Name | Description |
|---|---|---|---|---|---|
| `BPM_PARAM` | RoundBlackSnapKnob | 30 to 300 BPM, step 1 | 120 | Master BPM | Internal master tempo when no tempo clock is patched |
| `RUN_PARAM` | CKSS | Off / On | On | Master Run | Start/stop the module when the Run input is unpatched |

Exact enum order (locked baseline for the append-only rule in later revisions): `ParamId` is, for each channel 1–8 in order, `CH<n>_RATIO_PARAM`, `CH<n>_SWING_PARAM`, `CH<n>_RUN_PARAM`, then `BPM_PARAM`, `RUN_PARAM` (26 total). `InputId` is `MASTER_CLOCK_INPUT`, then `CH2_CLOCK_INPUT` through `CH8_CLOCK_INPUT`, then `SWING_CV_INPUT`, `RESET_INPUT`, `RUN_INPUT` (11 total); the `MASTER_CLOCK_INPUT` naming exception is intentional and locked because Channel 1's jack is the Master Clock Input and has no own-input ID. `OutputId` is `CH1_CLOCK_OUTPUT` through `CH8_CLOCK_OUTPUT` (8 total). New params, inputs, and outputs in later revisions append at the ends of these enums.

There is no master level, mute, or protection parameter. Clock outputs are trigger pulses, not audio.

## Input IDs

### Per-Channel Clock Inputs

| Input ID | Name |
|---|---|
| `MASTER_CLOCK_INPUT` | Master Clock Input |
| `CH_X_CLOCK_INPUT` (channels 2–8) | Channel X Clock Input |

### Master Inputs

| Input ID | Name |
|---|---|
| `SWING_CV_INPUT` | Swing CV Input |
| `RESET_INPUT` | Reset Input |
| `RUN_INPUT` | Run Input |

## Output IDs

| Output ID | Name |
|---|---|
| `CH_X_CLOCK_OUTPUT` (channels 1–8) | Channel X Clock Output |

Channel 1's output at ratio ÷1 is the master clock output only as a clean regenerated master when Channel 1's swing is 0% and its Run is On. Other channels derive from Master Clock Input edges, never from Channel 1's output jack.

## Tempo Architecture

Effective tempo sources, in priority order per channel:

1. **Channel's own clock input**, when patched and holding a valid measured interval: that channel derives its rate from its own measured pulse interval. A patched own input with no valid interval yet (first pulse, or stale) falls through to master tempo for display and tempo-fallback purposes below; divider edge counting still waits for that channel's own edges.
2. **Master tempo**, for channels whose own input is unpatched or has no valid interval:
   - If the Master Clock Input is patched and holding a valid derived interval, the derived tempo from its pulse intervals (each pulse counts as one beat) overrides the BPM knob.
   - Otherwise the BPM knob value.

With nothing patched into any clock input, the internal BPM clock is the source for every channel. The module is therefore a standalone clock generator as well as a divider/multiplier for external clocks.

Derived BPM validity (locked, per source — Master Clock Input and each channel's own input independently): each source holds its last measured interval, a held derived BPM from that interval, and its last edge time. The first edge on a source records time only; no interval exists yet. Derived BPM is `60 / interval seconds`, clamped to 30–300 BPM, held until the next valid edge, with no averaging. A held value is valid while the time since that source's last edge is no more than twice its last measured interval; past that the source is stale for tempo purposes. If a new interval is more than twice the previous interval, that gap interval is discarded: the edge only re-records the time, derived tempo stays invalid, and the following edge measures a fresh interval. Clamp scope: the 30–300 clamp applies to the derived BPM value used for display and tempo fallback. Divider counting is edge-driven and unaffected by the clamp. Multiplier subdivision spacing and swing output period use the raw measured interval in seconds when a valid interval exists, not the clamped BPM. When a source is invalid or stale, display and tempo fallback follow the priority above, and multiplier first-group prediction and swing period use the fallback period `60 / effective fallback BPM`; dividers simply wait for real edges. A still-patched external clock that stops never free-runs from the BPM knob: dividers wait for the next edge or unpatch, and only display/fallback uses fall back after the validity window. Multipliers fall back to the master BPM period (knob or valid derived master tempo) until their source's second pulse is measured.

## DSP Behaviour

### Divider Channels

- The channel counts source pulses (own input edges when patched, otherwise master pulses from the Master Clock Input edges or the internal BPM clock).
- The counter starts at 0 on load and on Reset and is a 64-bit integer (it increments on every source pulse and never wraps in practice). A pulse is emitted when `counter % divisor == 0` at an incoming source pulse, then the counter increments. Dividers therefore emit on the first source pulse after load or Reset, then every nth pulse, aligned on the downbeat.
- Tempo source changes do not reset counters. Patching or unpatching the channel's own input, the Master Clock Input, or tempo clock pulses arriving or stopping never resets counts.
- Ratio changes within divider mode preserve the counter exactly and apply the literal modulo rule with the new divisor from the next source pulse: emit when `counter % newDivisor == 0`, then increment. Example: counter at 5, changing ÷2 to ÷3 — the next pulse tests 5 % 3 (no emission), the following tests 6 % 3 (emission). There is no phase realignment on a ratio change. Ratio knob, BPM knob, tempo source, swing, and Run changes never reset the counter; only Reset Input, module reset, and patch load zero it.
- Mode switches: switching divider to multiplier retains the divider counter frozen (multiplier subdivisions do not increment it). Switching multiplier to divider discards pending subdivisions and resets multiplier elapsed/index (see Multiplier Channels); the retained counter resumes from its frozen value at the next source pulse, tested against the current divisor. Swing parity across switches is specified under Swing.

### Multiplier Channels

Scheduling model (locked, phase-threshold): each multiplier channel keeps elapsed seconds since its last source edge, a predicted interval in raw seconds, and its next subdivision index. The previous interval predicts the next interval, assuming steady tempo; the current interval cannot be known until the next edge.
- Each source pulse emits the first multiplied pulse immediately on the edge, resets elapsed time to 0, and sets the predicted interval: the just-completed raw measured interval for that source when valid, otherwise the fallback period `60 / effective fallback BPM` at that moment (before a first interval exists for a source, the master BPM period is used).
- Remaining subdivisions fire in the first engine sample where elapsed time reaches their fraction of the predicted interval. Exact fractions: ×2 at 0 and 1/2; ×3 at 0, 1/3, 2/3; ×4 at 0, 1/4, 1/2, 3/4 of the predicted interval.
- Early next edge: if the next source edge arrives before all predicted subdivisions have fired, the old group's remaining subdivisions are discarded, never fired in a burst and never carried over. When a subdivision falls due in the same sample as the next source edge, the edge wins: the old pending subdivision is discarded and the new group's first pulse is that sample's pulse. After a group's last subdivision, the channel emits nothing until the next source edge.
- Mid-interval changes: predicted interval and multiplier count are frozen at the edge. Ratio knob, BPM knob, and tempo-fallback changes mid-interval do not reschedule the current group; a new ratio applies from the next source edge. Swing changes are covered under Swing below.
- Source patch/unpatch mid-interval cancels pending subdivisions and resets elapsed time and subdivision index; the first edge on the new source uses the fallback period. Switching a channel out of multiplier mode discards its subdivision phase. Tempo source changes never reset the divider counter (see Divider Channels).

### Swing

- Within each channel's own output pulse stream, every second scheduled pulse (2nd, 4th, 6th, ...) is delayed by `effectiveSwing × outputPeriod`, computed at scheduling time and frozen. Pulse width is unchanged at 5 ms after the delayed start.
- Output period (locked): `effective source period × ratio factor`, ratio factor being the divisor for ÷ channels and `1/multiplier` for × channels. The effective source period is the raw measured interval when valid, otherwise the fallback period `60 / effective fallback BPM` (internal-clock channels use the knob period the same way). Divider: raw interval × divisor, or fallback × divisor. Multiplier: raw interval / multiplier, or fallback / multiplier.
- Scheduling moment: divider pulses schedule at the source-edge emission, the first multiplier pulse at the edge, and later subdivisions when their phase threshold is reached (not at the group edge). Swing knob and Swing CV are sampled at that moment; stored knob values are never overwritten. Effective swing per channel is its Swing knob value (0–0.6 raw, displayed 0–60%) plus the global Swing CV contribution `clamp(V/10, -1, 1) × 0.6` when patched, clamped to 0–0.6. Unpatched or 0 V leaves knob values unchanged. The Swing quantity displays the knob value normally; while Swing CV is patched it displays the effective clamped swing percentage from the latest sampled CV snapshot (a moving CV therefore speaks its momentary value), and typed percentage entries set the base knob value.
- Parity: flips per scheduled output pulse, starting undelayed (1st scheduled undelayed, 2nd delayed, alternating), including pulses scheduled while the channel's own Run is Off, so re-enabling re-enters with swing phase in step with the counters. Subdivisions discarded before their due moment by an early next edge were never scheduled and do not flip parity. Parity survives source patch/unpatch, ratio and mode switches, tempo and BPM changes, global Run stops, and per-channel Run off/on; only Reset Input, module reset, and patch load reset it to undelayed-first.
- Pending delayed pulses: once scheduled, a swing-delayed pulse fires at its frozen time regardless of swing knob/CV, tempo, ratio, mode, or source changes. Exceptions: a global stop freezes its timer and resumes it exactly; a pulse falling due while its channel Run is Off is dropped at due time (turning the channel off and back on before the due moment does not cancel it); Reset Input and module reset cancel pending delayed pulses together with the parity reset. Pending delayed pulses queue per channel in scheduled order (delays are at most 60% of the output period, so the queue holds at most one under steady prediction, but order is preserved after tempo jumps or wrong fallback predictions).

### Run and Reset

- **Global Run:** the Run switch controls running when the Run input is unpatched. A patched Run input overrides by level: at or above 1 V the module runs, below 1 V it stops. While stopped, the internal BPM phase, all divider counters, and multiplier subdivision timers freeze; pending subdivided or swing-delayed pulses pause and resume without catch-up bursts; all outputs stay low. Pending timers (swing-delayed pulses waiting to fire and multiplier subdivision phase) are preserved exactly across a stop and resume on Run. Exception: a 5 ms output pulse already sounding at the stop moment is cancelled — its remaining width is discarded and never refires on resume. The same active-pulse cancellation applies when a per-channel Run switch turns a channel off mid-pulse.
- **Per-channel Run:** Off forces that channel's output low while its divider counter and multiplier phase keep advancing with the source, so re-enabling re-enters in phase. Scheduled pulses that fall due while the channel is off are dropped.
- **Same-sample ordering (locked):** Run and Reset are sampled before internal-clock advance, source-edge handling, scheduling, and emission. Reset edge plus source edge in one sample: Reset clears first, then the source edge is the first pulse after Reset. Run falling in the sample a pulse falls due: the module is stopped that sample, pending timers do not advance or fire. Per-channel Run off in the sample a divider pulse emits: the pulse is scheduled (counter increments, parity flips) and its output dropped. A queued swing-delayed pulse falling due in the same sample as a newly scheduled pulse fires in scheduled order (or drops if its channel is Off that sample).
- **Edges while globally stopped:** edge detectors consume the signal each sample so no phantom edge fires on resume, but edges are ignored: no counter increments, no subdivision elapsed advance, no pending countdown, and derived-tempo last-edge timestamps are not updated (validity ages continue in real time). On resume, counters, phases, parity, and pending timers continue as frozen; the first source edge after resume is processed normally, and its stop-spanning interval is normally discarded by the gap rule, so that multiplier group uses the fallback period until measurement re-establishes.
- **Reset input:** a rising edge (Schmitt trigger) resets every divider counter to 0, multiplier subdivision phase to the interval start, swing pulse parity to the first (undelayed) pulse, cancels pending delayed pulses and any active pulse, clears measured intervals and derived validity (edge timestamps reset, so the next edge is a fresh first pulse), and sets the internal BPM clock phase to zero. Ratios, swing amounts, tempo source settings, and Run states are unchanged. Reset works whether or not the module is running, clearing state while outputs stay low until Run resumes.

### Lifecycle State Clearing and Internal Clock Phase

State elements are: divider counters, multiplier elapsed/index, swing parity, pending delayed queue, active pulse, per-source measured intervals and derived validity with edge timestamps, and internal BPM clock phase.

- **Cleared to initial state** (counters 0, multiplier elapsed/index reset, parity undelayed-first, pending queue and active pulse cancelled, measured intervals and derived validity cleared with timestamps reset, internal phase 0): patch load; Rack preset applied to a live module; module reset/Initialize (parameters also restored to locked defaults); Reset Input (parameters unchanged, so the next source pulse is a fresh downbeat with fallback prediction until re-measured).
- **Source patch/unpatch:** divider counters, swing parity, and the pending swing-delayed queue are preserved (queued pulses still fire at frozen times); multiplier elapsed/index reset and pending subdivisions cancelled; only the affected source's measured interval and derived validity clear. Internal phase follows the rules below.
- **Ratio, BPM knob, swing knob/CV, and tempo changes:** no runtime state clears. New ratio applies from the next edge/group; new swing applies at next scheduling, per earlier sections.
- **Mode switch:** divider counter retained frozen; multiplier phase discarded only when leaving multiplier mode.
- **Global Run stop/start and per-channel Run off/on:** nothing clears (active pulse remainder cancelled at the stop/off moment only).
- **Bypass:** `process()` stops being called, so all runtime state freezes in module time and resumes on unbypass.
- **Randomize:** Rack parameter randomisation only; no runtime state clears (counters, phases, parity, measured intervals, and pending queues carry over). The nine Run switch quantities (Master Run and Channel 1–8 Run) are marked non-randomisable so Randomize can never silently stop the module; Ratio, Swing, and Master BPM keep Rack's default randomisable behaviour.

Internal BPM clock phase (locked):

- On load the phase starts at 0, so the first internal beat arrives one full knob period after load (0.5 s at 120 BPM, 2 s at 30 BPM), not immediately.
- While the Master Clock Input is patched, internal phase freezes at its current fraction and the internal clock emits nothing; master-following channels use external edges only. On unpatch, the phase resumes from the frozen fraction, so the next internal beat arrives within one period, unrelated to the last external edge.
- Reset Input and module reset zero the phase, so the next internal beat is one full period later.
- Changing the BPM knob mid-beat preserves the phase fraction: the accumulator keeps its beat fraction and the new rate applies from that point.

### Output Pulses

- Every clock output is a fixed 5 ms pulse at 10 V when high, 0 V otherwise, including divided, multiplied, swung, and internally generated pulses.
- Swing delays the pulse start only; width stays 5 ms.

## Context Menu

Only Rack built-in menu items plus:

1. **Reset module to defaults**

There are no custom preset menus. Rack's built-in Preset menu provides full-module user presets via Save As.

## JSON Save/Load (Patch)

Parameter values are saved by Rack automatically. Divider counters, multiplier phases, swing parity, derived tempos, and internal clock phase are runtime state and are intentionally not saved; counters restart at zero on patch load, so the first source pulse after load is a downbeat for every divider.

On module reset: restore every locked default, counters and phases to zero, and derived tempo state cleared back to the Master BPM knob.

## Defaults

- Ratios: Channel 1 ÷1, Channel 2 ÷2, Channel 3 ÷3, Channel 4 ÷4, Channel 5 ÷6, Channel 6 ÷8, Channel 7 ×2, Channel 8 ×3
- Swing: 0% on every channel
- Per-channel Run: On for every channel
- BPM: 120
- Global Run: On, unpatched inputs throughout
- Counters and phases: zero, aligned on the first master pulse

## Accessibility (RackAccess)

- Standard Rack widgets, params, ports, and menus only. No custom widgets, no lights, and no visual-only state.
- Explicit names throughout: `Master Clock Input`, `Channel 3 Clock Input`, `Channel 3 Ratio`, `Channel 3 Swing`, `Channel 3 Run`, `Channel 3 Clock Output`, `Master BPM`, `Swing CV Input`, `Reset Input`, `Master Run`, `Run Input`.
- Ratio knobs display computed output BPM first with the ratio in parentheses, readable by VoiceOver and updating with tempo source changes.
- Tab order: Channels 1–8 each complete (Clock Input, Ratio, Swing, Run, Clock Output), then master section (BPM, Swing CV Input, Reset Input, Run switch, Run Input).
- All parameters are MIDI-mappable via MIDI-Map and ConFlyp-compatible, including per-channel Ratio, Swing, and Run switches, so external control setups can drive any channel without patching CV.
- No hidden gestures or context-menu-only performance controls. Tempo source selection is by patching, announced by the resulting BPM displays.

## Not Included (Out of Scope)

- Audio outputs, pitch/gate outputs, or per-channel level controls (outputs are fixed 5 ms clock pulses)
- A second master tempo input beyond Channel 1, or per-channel BPM knobs
- Pattern sequencing, euclidean rhythms, or probability gating
- Lights or visual tempo indicators
