# ClockStep - Accessibility Notes (RackAccess)

## Core Principles

- Standard VCV widgets, params, ports, and menus only. No custom widgets, lights, or visual-only state.
- No mouse-only or hidden-gesture-only interactions for important actions.
- All params must be readable by VoiceOver via RackAccess.
- All params must be MIDI-mappable via standard Rack MIDI-Map and ConFlyp-compatible.
- Clear, specific names for every param, port, and menu item, with real-unit readouts wherever a meaningful unit exists.
- Contiguous functional groups in panel layout and RackAccess tab order: each channel complete in its row, then the master section.

## Control Naming Convention

Explicit channel numbering throughout:

- `Master Clock Input` (Channel 1 input)
- `Channel 2 Clock Input` through `Channel 8 Clock Input`
- `Channel 1 Ratio`, `Channel 1 Swing`, `Channel 1 Run`, `Channel 1 Clock Output` (and equivalents for Channels 2–8)
- `Master BPM`, `Swing CV Input`, `Reset Input`, `Master Run`, `Run Input`

Ratio knobs display the resulting tempo first, for example `60 BPM (÷2)`, so VoiceOver users hear the musically meaningful rate rather than only a ratio symbol. The display updates when the BPM knob or a patched tempo clock changes.

## Tab Order Groups

Controls are added to the widget in this exact order:

1. **Channels 1–8**, each complete and contiguous: Clock Input (Master Clock Input for Channel 1), Ratio, Swing, Run, Clock Output
2. **Master section:** BPM, Swing CV Input, Reset Input, Run switch, Run Input

## Tempo and Ratio Feedback

- Ratio displays are the primary tempo feedback: each channel's display reflects its own effective tempo source (own valid derived input when patched, otherwise master tempo), formatted exactly as locked in `Module_Specs.md`, including the `, no clock` suffix when the selected external source currently has no valid interval and the `, stopped` suffix when the module is globally stopped or the channel's Run is Off. The rate portion is the effective tempo (above 300 BPM external clocks display from the clamped 300 BPM derived value even though divider edges follow the real clock; the exact source BPM cannot be recovered from rounded output BPM for large divisions).
- Swing displays read as percentages on the same 0–60% scale as Tropic Step and Tropic Raine, so the value spoken here matches the value spoken by the sequencers when the same mental amount is intended.
- Run switches read Off/On directly and speak their switch positions. A patched Run Input overrides Master Run by voltage level; that effective stopped state is spoken by the ratio displays' `, stopped` suffix (also spoken for a channel whose own Run is Off), not by the switch readout.

## Context Menu Accessibility

The module's own context menu contains only standard Rack items added by this module:

- `Reset module to defaults`

Rack's built-in module menu items (Preset, Initialize, Randomize, Bypass, and others) remain available as usual. Initialize is equivalent to Reset module to defaults, including runtime-state clearing per the lifecycle matrix in `Module_Specs.md`. There are no custom preset menus and no hidden tempo or ratio menus; every musical control is a named panel parameter or port.

## MIDI and ConFlyp Compatibility

- All 26 parameters are standard Rack params, automatically MIDI-mappable via MIDI-Map.
- ConFlyp can target any parameter by its clear name, including per-channel Ratio, Swing, and Run, and the global Master BPM and Master Run controls.
- Clock, swing CV, reset, and run inputs are standard Rack ports, driven directly from sequencers, LFOs, envelopes, or other modules' clock outputs.
- Patching a clock into the Master Clock Input or a channel input is the tempo override mechanism; it requires no menu navigation.

## No Visual-Only Information

- There are no lights, meters, or displays. Ratio, effective BPM, swing amount (effective snapshot while Swing CV is patched), and effective run state (via the ratio `, stopped` suffix) are available through named parameters with spoken values. Honest limitations: divider counters, subdivision phase, swing parity, and internal phase are runtime-only and are inferred by listening from a known Reset or load (a conscious tradeoff; source changes never silently reset them); valid-derived versus knob tempo is not name-announced (both display plain BPM, with `, no clock` when a selected external source is invalid); and ratio displays are pull-only, speaking on query rather than pushing announcements when tempo or Run changes while focus is elsewhere.
- Panel row labels in the SVG artwork are supplementary only. Channel identity is always carried by parameter and port names.

## What Is NOT Accessibility-Friendly (Avoided)

- Ratio-only readouts that leave the resulting tempo to mental arithmetic
- Per-channel tempo knobs that would require comparing eight independent BPM values by ear
- Hidden counters or phase state that silently reset on tempo source changes
- Mouse-only drag gestures or hidden modifier-key combinations
- Shrinking controls or hiding the master section to fit a narrower panel
- Visual-only pulse indication with no corresponding named output or parameter
