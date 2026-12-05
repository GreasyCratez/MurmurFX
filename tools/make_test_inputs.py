#!/usr/bin/env python3
"""Murmur FX's test inputs: a drum loop and a piano phrase, made here from code (additive and noise synthesis), so the
tests need no recorded audio. They are the same as two of the Murmur instrument's built-in sources.

    python tools/make_test_inputs.py        writes build/test-inputs/04 Felt Piano.wav and 15 Drum Loop.wav

tools/run_tests.py runs this when the files are missing. Needs numpy. Deterministic: the same files every run.
The files are test data only; they are not part of the plugin.
"""
import math
import os
import struct

import numpy as np

SR = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "build", "test-inputs")

def hz(midi):
    return 440.0 * 2.0 ** ((midi - 69) / 12.0)


def t_axis(sec):
    return np.arange(int(sec * SR)) / SR


def fade(x, a=0.01, r=0.05):
    n = len(x)
    na, nr = int(a * SR), int(r * SR)
    env = np.ones(n)
    if na > 0:
        env[:na] = np.linspace(0, 1, na) ** 2
    if nr > 0:
        env[-nr:] = np.linspace(1, 0, nr) ** 2
    return x * env


def spec_filter(x, fn):
    """Static filter in the frequency domain: fn(freqs) -> gain."""
    n = len(x)
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(n, 1.0 / SR)
    return np.fft.irfft(X * fn(f), n)


def lowpass_gain(fc, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (f / fc) ** (2 * order))


def highpass_gain(fc, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (np.maximum(f, 1e-3) / fc) ** (-2 * order))


def bandpass_gain(fc, q):
    return lambda f: 1.0 / np.sqrt(1.0 + (q * (f / fc - fc / np.maximum(f, 1e-3))) ** 2)


def write_wav(name, chans):
    os.makedirs(OUT, exist_ok=True)
    chans = [spec_filter(c, highpass_gain(18, 2)) for c in chans]       # no DC, no sub-sonic rumble
    m = max(np.max(np.abs(c)) for c in chans)
    chans = [c * (0.89 / m) for c in chans]
    data = np.stack(chans, axis=1) if len(chans) > 1 else chans[0][:, None]
    data = np.clip(np.round(data * 32767.0), -32768, 32767).astype("<i2")
    path = os.path.join(OUT, name + ".wav")
    ch = data.shape[1]
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + data.nbytes) + b"WAVE")
        f.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, ch, SR, SR * ch * 2, ch * 2, 16))
        f.write(b"data" + struct.pack("<I", data.nbytes) + data.tobytes())
    print("  %-22s %5.2f s  %s  %4d KB" % (name, data.shape[0] / SR, "stereo" if ch == 2 else "mono  ", os.path.getsize(path) // 1024))


def stereo(l, r, peak=0.89):
    m = max(np.max(np.abs(l)), np.max(np.abs(r)))
    g = peak / m if m > 0 else 1.0
    return [l * g, r * g]


def piano_note(n, dur, vel=1.0):
    t = t_axis(dur)
    f0 = hz(n)
    x = np.zeros_like(t)
    for h in range(1, 18):
        fr = f0 * h * math.sqrt(1 + 0.0004 * h * h)
        if fr > 9000:
            break
        decay = 1.2 + 0.25 * h
        a = vel * math.exp(-0.35 * h) * (1.0 / h ** 0.5)
        x += a * np.exp(-decay * t * (1 + 0.15 * (n - 48) / 12)) * np.sin(2 * np.pi * fr * t)
    att = np.minimum(1.0, t / 0.004)
    thump = np.exp(-t * 60) * np.sin(2 * np.pi * 70 * t) * 0.15 * vel
    return (x * att + thump)


def felt_piano():
    seq = [(0.0, 48, 0.9), (0.0, 55, 0.6), (0.7, 60, 0.7), (1.4, 64, 0.65), (2.1, 67, 0.6), (2.8, 71, 0.55),
           (3.5, 64, 0.6), (3.5, 53, 0.7), (4.2, 69, 0.55), (4.9, 72, 0.5), (5.6, 67, 0.55)]
    total = 7.0
    out = []
    for side in (0, 1):
        x = np.zeros(int(total * SR))
        for st, n, v in seq:
            note = piano_note(n, total - st, v)
            pan = 0.5 + (n - 60) / 40.0
            g = (1 - pan) if side == 0 else pan
            i = int(st * SR)
            x[i:i + len(note)] += note[: len(x) - i] * (0.6 + 0.8 * g)
        x = spec_filter(x, lowpass_gain(3200, 1))
        out.append(fade(x, 0.002, 0.4))
    return stereo(*out)


def drum_loop():
    bpm = 92.0
    beat = 60.0 / bpm
    total = 8 * beat
    n = int(total * SR)
    x = np.zeros((2, n))
    rng = np.random.default_rng(5)

    def put(sig, at, pan=0.5):
        i = int(at * SR)
        m = min(len(sig), n - i)
        x[0, i:i + m] += sig[:m] * math.cos(pan * math.pi / 2) * 1.414
        x[1, i:i + m] += sig[:m] * math.sin(pan * math.pi / 2) * 1.414

    def kick():
        t = t_axis(0.5)
        f = 45 + 110 * np.exp(-t * 30)
        return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t * 7) * 0.9

    def snare():
        t = t_axis(0.35)
        noise = spec_filter(rng.normal(0, 1, len(t)), bandpass_gain(3000, 0.7))
        return (0.4 * np.sin(2 * np.pi * 190 * t) * np.exp(-t * 25) + 0.5 * noise / np.max(np.abs(noise)) * np.exp(-t * 14))

    def hat(open_=False):
        t = t_axis(0.25 if open_ else 0.06)
        noise = spec_filter(rng.normal(0, 1, len(t)), highpass_gain(7000, 2))
        return noise / np.max(np.abs(noise)) * np.exp(-t * (12 if open_ else 70)) * 0.3

    kicks = [0, 1.5, 2.5, 4, 5.5, 6.75]
    snares = [1, 3, 5, 7]
    for b in kicks:
        put(kick(), b * beat)
    for b in snares:
        put(snare(), b * beat, 0.45)
    for k in range(16):
        put(hat(k % 4 == 3), k * beat / 2 + (0.02 if k % 2 else 0), 0.65 if k % 2 else 0.35)
    put(snare() * 0.3, 7.75 * beat, 0.55)
    return stereo(x[0], x[1])


INPUTS = [("04 Felt Piano", felt_piano), ("15 Drum Loop", drum_loop)]


def main():
    print("make_test_inputs: writing %s" % os.path.abspath(OUT))
    for name, fn in INPUTS:
        write_wav(name, fn())


if __name__ == "__main__":
    main()
