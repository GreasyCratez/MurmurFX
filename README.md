# Murmur FX

Murmur FX is a live granular effect for Akai MPC standalone hardware. It keeps the last 10 seconds of the input and
plays a cloud of grains from them.

![Murmur FX, the GRAINS page](docs/screenshots/murmur-fx.png)

- Position (how far back), Size, Density, Spray and Jitter for the grains.
- Pitch, and pitch spray that can lock to a scale.
- Reverse, pan spray and gain spray.
- Grain window shape: Sides, Tilt, Curve.
- Freeze stops the recording. Scan then moves through the frozen 10 seconds.
- Feedback into the history, Tempo Sync, and Duck (the cloud gets quieter while the input is loud).
- Filter, drift chorus, ping-pong delay and reverb.
- A touch surface: a touch strip that plays the target you pick (Position by default: reach back in time), and the
  cloud pad (Spray across, Density up).
- 14 programs.

It uses the same grain engine as the Murmur instrument (GreasyCratez/Murmur).

The full manual is in [docs/MANUAL.md](docs/MANUAL.md).

## Requirements

- An MPC standalone (X, Live, Live II, One, One+, Key 61, Key 37, Force, Live III, XL) with MPC OS 3.10.1 or later.
- Preferences > Enhancements (Beta) > Enable Enhancements, then External Plugin Support. Restart if the MPC tells you to.

## Install

Use the OpenMPC Plugin Manager, or do these steps:

1. Download `Murmur-FX-<version>-mpc-sdk.zip` from the releases page.
2. Unzip it. You get the folder `GreasyCratez - VST - Murmur FX`.
3. Copy that folder into the folder `VST2 Plugins` at the top of a drive the MPC can see. Make the folder if it is not
   there.
4. Insert Murmur FX as an effect on a track, a program or a return.

Murmur FX does not read or write files.

## MPC Sample (Knob FX)

Murmur FX also runs on the MPC Sample as Knob FX. It was not tested on an MPC Sample.

1. Install MPC Sample firmware 1.4.0 or later.
2. Turn on MIDI Config > Dev Enhancements (Beta), then Custom Plug-In Support.
3. Put the MPC Sample in SD Card Access mode.
4. Copy the folder `GreasyCratez - VST - Murmur FX` to the microSD card, as Akai's SDK document `docs/knob-fx.md`
   tells you.

On the MPC Sample these six knobs are the full interface. There is no screen, so there is no Freeze key and no touch
surface.

| | Knob 1 | Knob 2 | Knob 3 |
|---|---|---|---|
| Knobs | Mix | Size | Density |
| Shift + knobs | Pitch | Spray | Feedback |

## Pages and Q-Links

The Q-Links are in **rows**. Each row of four knobs on the screen is one Q-Link bank, read left to right. The MPC
shows a frame around the bank that the Q-Links control.

| Key | Tab | Q-Link banks (rows, left to right) |
|---|---|---|
| GRAINS | GRAINS | Position, Size, Density, Spray / Pitch, Pitch Spray, Scale, Reverse / Scan, Jitter, Pan Spray, Gain Spray / Mix, Feedback, Duck, Level |
| GRAINS | TOUCH | Goes To, Depth, Flock Lag, Snap Scale (strip) |
| SHAPE | SHAPE | Sides, Tilt, Curve, Size / Cutoff, Resonance, Drift, Width |
| SPACE | SPACE | Time, Feedback, Tone, Mix (delay) / Size, Decay, Damping, Mix (reverb) / Pre-Delay |

On the GRAINS page the four banks are four panels: top left, top right, bottom left, bottom right.

**Program mode Q-Links (1 to 16):** Mix, Position, Size, Density, Spray, Pitch, Pitch Spray, Feedback, Scan, Reverse,
Time Jitter, Cutoff, Drift, Delay Mix, Reverb Mix, Level.

### Skin previews

| | |
|---|---|
| ![GRAINS](docs/skin-preview/Murmur%20FX%20-%2001%20GRAINS%20GRAINS.png) | ![TOUCH](docs/skin-preview/Murmur%20FX%20-%2002%20GRAINS%20TOUCH.png) |
| ![SHAPE](docs/skin-preview/Murmur%20FX%20-%2003%20SHAPE%20SHAPE.png) | ![SPACE](docs/skin-preview/Murmur%20FX%20-%2004%20SPACE%20SPACE.png) |

The previews are offline renders.

## Tested on

| Version | Device | MPC OS | Date |
|---|---|---|---|
| 0.3.4 | MPC Key 61 | 3.11.0.12 | 2026-12-28 |
| 0.3.3 | MPC Key 61 | 3.10.1.12 | 2026-12-14 |
| 0.3.2 | MPC Key 61 | 3.10.1.12 | 2026-12-06 |
| 0.3.1 | MPC Key 61 | 3.10.1.12 | 2026-12-06 |
| 0.2.0 | MPC Key 61 | 3.10.1.12 | 2026-12-05 |

From [tested.json](tested.json). Not tested on a 64-bit MPC or on an MPC Sample.

## Build from source

Put this folder in `<sdk>/plugins/` of Akai's MPC Plugin SDK, or set `MPC_SDK`. Then run
`python tools/build_all.py` (needs Python with numpy and Pillow). Releases: [docs/RELEASING.md](docs/RELEASING.md).

The engine in `src/mm/`, `tests/mini_host.h` and `tools/make_skin.py` are the same files as in the Murmur repo. Keep
the copies identical.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

- Code: MIT, Copyright (c) 2026 GreasyCratez. See [LICENSE](LICENSE).
- Skin fonts: Barlow Semi Condensed and Montserrat, SIL Open Font License 1.1 (`tools/fonts/OFL*.txt`). The plugin
  ships only the images drawn with them.
- The test inputs (`tools/make_test_inputs.py`) are made from code. They are not part of the plugin.
- No code from MPC firmware or Steinberg's VST SDK. Built on the MPC Plugin SDK's header-only framework.

## Changes

- 0.3.4 (2026-12-28): switching presets quickly is much lighter on the MPC. A pick no longer clears the long sound memories in one go, and only the knobs that changed are sent to the screen, once you stop on a preset. The sound, the parameters and the presets are the same. Tested on the MPC Key 61 (MPC OS 3.11.0.12).
- 0.3.3 (2026-12-12): picking a preset in the MPC's PRESET menu now moves the knobs on the screen to the preset's values. Before, the sound changed but the knobs kept showing the old settings. Sound and parameters unchanged.
- 0.3.2 (2026-12-06): Level-matched: switching it on no longer jumps in volume against the dry signal (cause: Level is a square law, so the default 80 % was -3.9 dB; default is now 100 %, 0 dB).
- 0.3.1: the ribbon under the strip and the Steer / Bow switch are gone (they did not work on the MPC). Their
  parameters stay, hidden, not automatable and ignored, so saved projects load; a project saved in Bow mode plays
  normally. The strip and the cloud pad are taller. Programs: Bow Scratch > Scratch, Ribbon Pitch > Strip Pitch (the
  strip on Pitch), Two Times keeps its second cloud on the strip (Cloud 2). The TOUCH tab has one Q-Link set: Goes To,
  Depth, Flock Lag, Snap Scale.
- 0.3.0: the drawn history picture is replaced by a touch strip with a target chip and pick-list (Position, the
  default, plays the Position knob itself; the rest bend around their knob). Position is a new target for the strip
  and the ribbon; the ribbon's target has a chip on the main page too; the orb is now the cloud pad, framed like the
  strip. Parameters renamed (ids kept): Touch Y > Strip, Pad Y > Strip To, Pad Y Depth > Strip Depth, Pad Spring >
  Strip Spring, Pad > Touch Strip, Orb Pad > Cloud Pad. New screen parameter Open List (last). Bow Scratch and Two
  Times now put the strip on Position.
- 0.2.0: touch surface (history pad, ribbon, orb pad, Steer and Bow), TOUCH tab, 3 touch programs.
- 0.1.0: first version.
