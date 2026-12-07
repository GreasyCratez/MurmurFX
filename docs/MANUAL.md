# Murmur FX manual

Murmur FX is a live granular effect for MPC standalone hardware and the MPC Sample (Knob FX). This manual is for
version 0.2.0.

## 1. How Murmur FX makes sound

1. Murmur FX records the last 10 seconds of its stereo input into a history.
2. It plays a cloud of short grains from the history.
3. Each grain reads from Position (how far back), with a random offset (Spray). It has its own length (Size), pitch,
   pan and level.
4. A window shape fades each grain in and out (Sides, Tilt, Curve).
5. The cloud goes through the filter, drift chorus, width, delay and reverb.
6. Mix sets the balance of input and cloud. Level sets the output.

Signal flow:

```
in --+------------------------------------------------------------ dry ------+
     |                                                                       |
     +--> history (last 10 s) --> grains --> Filter -> Drift -> Width -> Delay -> Reverb
          ^  (Freeze stops writing)    |                                     |
          +---- Feedback --------------+               Duck (loud input = quieter cloud)
                                                       Mix (equal power) <---+
                                                             |
                                                Level -> out
```

Grains never read across the write head (the point where the newest audio meets the oldest). A grain that plays
faster than real time starts far enough back. A slow or reversed grain does not start so far back that it runs off
the end.

## 2. Pages

The function keys are GRAINS, SHAPE and SPACE. Push GRAINS again to go to TOUCH.

The Q-Links are in rows. Each row of four knobs is one Q-Link bank, read left to right. Touch a knob to select its
bank. Double-tap a knob to type a value.

### 2.1 GRAINS > GRAINS

The top half is the touch surface (section 3). The keys on the left:

| Key | What it does |
|---|---|
| Freeze | On: the history stops recording. Scan then moves through the frozen 10 seconds. |
| Sync | On: Density sets a note division of the MPC tempo, not grains per second. |
| Kill Dry | On: no input signal at the output. Use it on a return (send / return). |

| Control | Range | What it does |
|---|---|---|
| Position | 0 to 100 % (shown in seconds) | How far back in the history the cloud reads. |
| Size | 5 to 2000 ms | Grain length. |
| Density | 0.5 to 200 /s | Grains per second. With Sync on: a note division. |
| Spray | 0 to 100 % | Random offset of each grain from Position. |
| Pitch | -24 to +24 st | Pitch of all grains. |
| Pitch Spray | 0 to 24 st | Random pitch of each grain. |
| Scale | Free, Octaves, Oct + 5th, Major Chord, Minor Chord, Major, Minor, Pentatonic, Chromatic | Locks Pitch Spray to these notes. Free: no lock. |
| Reverse | 0 to 100 % | Chance that a grain plays backwards. |
| Scan | -4 to +4 x | With Freeze on: speed at which the cloud moves through the history. 0 (Hold): no movement. |
| Jitter | 0 to 100 % | Random timing of grain starts. |
| Pan Spray | 0 to 100 % | Random pan of each grain. |
| Gain Spray | 0 to 100 % | Random level of each grain. |
| Mix | 0 to 100 % | Balance of input and cloud (equal power). |
| Feedback | 0 to 95 % | Sends the cloud back into the history. |
| Duck | 0 to 100 % | Makes the cloud quieter while the input is loud. |
| Level | 0 to 100 % | Output level. |

### 2.2 GRAINS > TOUCH

Settings for the touch surface.

| Control | Range | What it does |
|---|---|---|
| Show: Strip, Cloud Pad | On / Off | Shows or hides each zone. A hidden zone does not catch touches. |
| Freeze | On / Off | The same key as on GRAINS. |
| Springs Back (strip) | On / Off | On: the strip goes back to the centre when you lift your finger. Not for Position. |
| Goes To (strip) | Off, Pitch, Speed, Cloud 2, Size, Density, Spray, Pitch Spray, Cutoff, Mix, Reverse, Tone, Level, Position | What the strip plays. The same as the chip on GRAINS. |
| Depth (strip) | -100 to +100 % | How far the strip's ends reach, and in which direction. Not for Position. |
| Flock Lag | 0 to 3000 ms | How slowly the cloud follows your finger. 0: it jumps. |
| Snap: Off / Semitones / Scale | | For Pitch on the strip: glide, step in semitones, or step in the scale. At 50 % depth the strip's ends are +/-12 st. |
| Snap Scale | the Scale list | The scale for Snap: Scale. It is the same control as Scale on GRAINS. |

### 2.3 SHAPE

| Control | Range | What it does |
|---|---|---|
| Sides | 0 to 100 % | How much of a grain is fade. 100 %: all fade, no flat top. |
| Tilt | -100 to +100 % | Moves the peak of the grain: negative = swell, positive = pluck. |
| Curve | 0 to 100 % | Soft or sharp fades. |
| Size | 5 to 2000 ms | Grain length (the same control as on GRAINS). |
| Filter type | Off, Low Pass, Band Pass, High Pass | Filter mode. |
| Cutoff | 20 to 20000 Hz | Filter frequency. |
| Resonance | 0 to 100 % | Filter resonance. |
| Drift | 0 to 100 % | A slow, wide chorus. |
| Width | 0 to 200 % | Stereo width of the cloud. 100 %: no change. |

### 2.4 SPACE

The delay and the reverb are on the cloud only, not on the input.

| Control | Range | What it does |
|---|---|---|
| Tempo Sync | On / Off | Locks the delay time to the MPC tempo. |
| Ping Pong | On / Off | Echoes go left and right in turn. |
| Time | 1 to 2000 ms | Delay time. |
| Feedback | 0 to 95 % | Delay repeats. |
| Tone | 0 to 100 % | Delay brightness. |
| Mix | 0 to 100 % | Delay level. |
| Size | 0 to 100 % | Reverb room size. |
| Decay | 0.3 to 30 s | Reverb time. |
| Damping | 0 to 100 % | Reverb high-frequency loss. |
| Mix | 0 to 100 % | Reverb level. |
| Pre-Delay | 0 to 250 ms | Delay before the reverb. |

## 3. The touch surface

All zones are ordinary parameters. You can record touches as automation.

### 3.1 Zones

| Zone | Across | Up / down |
|---|---|---|
| Touch strip | Strip To. Position (default): how far back, "now" on the left; the Position knob follows your finger. Any other target: bent around its knob by Strip Depth, the centre is the knob | none |
| Cloud pad (right) | Spray | Density |

- **Pick what the strip plays:** touch the chip next to TOUCH STRIP. A list of targets opens over the strip. Touch
  one, then Done (or anywhere outside the list).
- Targets: Position, Pitch, Speed, Cloud 2, Size, Density, Spray, Pitch Spray, Cutoff, Mix, Reverse, Tone, Level, Off.
- For a bend, the centre (0.5) is always "no change". The strip's ends read "-" and "+".
- Cloud 2 adds a second read position in the past.
- Murmur FX has no live markers. (Up to 0.2.0 a fixed picture of a waveform stood here; 0.3.0 replaced it with the strip.)

### 3.2 Following the finger

- On Position, the cloud follows your finger. Flock Lag sets how slowly (0: it jumps).
- With Freeze on, dragging along the strip scratches through the frozen history.
- Up to 0.3.0 there was also a ribbon under the strip and a Steer / Bow switch. They are gone; projects that used
  them still load and play.

## 4. Programs

| # | Program | # | Program |
|---|---|---|---|
| 1 | Init | 8 | Dark Halo |
| 2 | Cloud Wash | 9 | Vocal Choir |
| 3 | Octave Shimmer | 10 | Drum Smash |
| 4 | Reverse Echoes | 11 | Infinite Bloom |
| 5 | Stutter Sync | 12 | Scratch |
| 6 | Tape Smear | 13 | Strip Pitch |
| 7 | Glitch Rain | 14 | Two Times |

The programs are levelled to within about 2.7 dB of each other over drums and piano.

## 5. Procedures

### 5.1 Scratch a frozen moment

1. Select the program Scratch.
2. Play the track.
3. Push Freeze at the moment you want to keep.
4. Drag your finger along the touch strip (on Position). The cloud moves through the frozen moment with your finger.

### 5.2 Use Murmur FX on a return

1. Insert Murmur FX on a return.
2. Turn on Kill Dry.
3. Send the tracks to the return.

### 5.3 Make an endless pad

1. Select the program Infinite Bloom.
2. Play a chord into the effect.
3. Push Freeze.
4. Turn Scan slowly to move through the frozen sound.

## 6. Limits

- The history is 10 seconds of stereo audio. It uses about 3.5 MB of memory.
- Sync sets Density in note divisions. Position stays in time, not in notes.
- On the MPC Sample only the six knobs in the README are available.
- Not tested on hardware: two fingers on two zones at the same time, Springs Back (a skin feature not tried on an MPC
  before), and touch moves recorded as automation.

## 7. CPU

| | Measured | Where |
|---|---|---|
| Host simulator, default program | 0.7 % of one core | desktop PC (for comparison only) |
| On the MPC | not measured | |

Expect about 4 to 10 % of one core for a default patch. This is an estimate. The reverb uses no CPU when its Mix is
0 %.

## 8. Threads and safety

Murmur FX has no worker thread. It sets up all memory in prepare(). The audio thread never allocates memory, locks,
logs or reads files.
