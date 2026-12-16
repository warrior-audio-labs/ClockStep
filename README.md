# ClockStep

This is ClockStep, A clock multiplier and divider  For VCV rack.  It was created because I wanted a clock multiplier and divider that I could understand in terms of BPM and Tempo such a thing did not appear to exist, so I made one.. It is completely compatible with rack access, and blind users should be able to use it with a screen reader. If you notice any bugs or errors, please feel free to get in touch. And report them And if you're a developer and feel that you can improve the plugin in any meaningful way, please feel free to submit a contribution for review. This plugin was completely vibe coded with AI, Opencode specifically. I am not a software developer and I do not claim to be. Please feel free to enjoy the plugin.

An accessible clock divider and multiplier for VCV Rack 2, built with
RackAccess compatibility first. With nothing patched in, its internal BPM
clock generates the master tempo and eight channel outputs run at divided or
multiplied rates from it. Patching a clock into the Master Clock Input
overrides the tempo for every following channel, and patching a channel’s own
input overrides that channel alone.

## Using ClockStep with VoiceOver and RackAccess

Tab order is grouped by channel, then the master section:

**Channels 1–8 (each complete, in order):**

- **Channel N Clock Input** — Channel 1’s input is the **Master Clock Input**.
  Any other channel with an unpatched input follows the master tempo
  internally; patching its own input makes it derive from that clock instead.
- **Channel N Ratio** — snapped selector: ÷8, ÷6, ÷4, ÷3, ÷2, ÷1, ×2, ×3, ×4.
  The display speaks the resulting tempo in BPM first, with the ratio in
  parentheses (for example “60 BPM (÷2)”), following the effective tempo from
  the BPM knob or a patched clock.
- **Channel N Swing** — 0–60%, delaying every second output pulse within its
  own period. Spoken in percent, including the global Swing CV below.
- **Channel N Run** — Off/On per channel. Off silences that output while its
  counter keeps counting, so it re-enters in phase.
- **Channel N Clock Output** — fixed 5 ms trigger pulses.

**Master section:**

- **Master BPM** — 30–300 BPM, default 120, snapped, spoken in BPM. With
  nothing patched in, this is the base clock rate.
- **Swing CV Input** — global additive swing modulation for all channels,
  clamped to 0–60% effective swing.
- **Reset Input** — a rising edge resets all divider counters, multiplier
  phases, swing phase, and the internal BPM clock phase.
- **Free Run** switch (default On: the clock keeps running like a plain BPM clock, ignoring the transport), **Master Run** switch and **Run Input** — the switch starts/stops the
  module; a patched Run input overrides the switch by level (1 volt or above
  runs). While stopped, timing state freezes and outputs stay low.

Behaviour notes: dividers emit on the first input pulse after load or reset,
then every nth pulse, so all divisions align on the downbeat. Multipliers emit
on the input edge, then subdivide the measured interval evenly. Changing tempo
source does not reset counters; only Reset does. Defaults: Channel 1 ÷1,
Channel 2 ÷2, Channel 3 ÷3, Channel 4 ÷4, Channel 5 ÷6, Channel 6 ÷8,
Channel 7 ×2, Channel 8 ×3; all swing 0%; BPM 120; all Run switches On. There
are no audio outputs, lights, or custom preset menus.

## Controls reference

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Channel N Ratio (×8) | ÷8 … ×4 (9 steps) | per-channel, see above | effective BPM with ratio, e.g. “60 BPM (÷2)” |
| Channel N Swing (×8) | 0–60% | 0% | percent, effective with Swing CV |
| Channel N Run (×8) | Off / On | On | On/Off |
| Master BPM | 30–300 BPM | 120 BPM | BPM |
| Master Run | Off / On | On | On/Off |

## Ports

| Port | Type | Notes |
|---|---|---|
| Master Clock Input | CV in | channel 1 clock input; overrides tempo for master-following channels |
| Channel 2–8 Clock Input | CV in | per-channel clock override |
| Swing CV Input | CV in | global additive swing |
| Reset Input | CV in | rising edge resets all counters and phases |
| Run Input | CV in | level override of Master Run (≥1 V runs) |
| Run Output | CV out | 10 V while the module is running, 0 V stopped (for chaining sequencers that need a play gate) |
| Channel 1–8 Clock Output | CV out | 5 ms trigger pulses at each channel’s divided/multiplied rate |

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/ClockStep-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v1.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

Design notes live in `docs/` (`Module_Specs.md`, `Accessibility_Notes.md`,
`Implementation_Plan.md`).

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence

ClockStep is free software under the **GNU General Public License v3.0 or
later** (see the `LICENSE` file). Original implementation; no third-party code
or content is included.
