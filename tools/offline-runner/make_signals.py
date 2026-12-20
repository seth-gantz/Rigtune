#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Signals and case list for the offline runner (docs/PLAN.md §1.2).

    python3 make_signals.py OUTDIR             # write the signals to OUTDIR
    python3 make_signals.py --cases FILE       # rewrite the committed case list

Every signal is a two-channel 32-bit float WAV: channel 1 is the measurement
microphone, channel 2 the reference, as Measurement's default routing
expects. The signals are made from seeded noise and closed-form filters, so
the same numpy and scipy give the same bytes; OUTDIR/signals.json records the
versions used and the SHA-256 of every file, and the parity job compares
those hashes before it compares any result.

Requires numpy and scipy.
"""

import argparse
import hashlib
import json
import os
import struct
import sys

import numpy as np
import scipy
from scipy import signal

DURATION = 5.0          # s; the longest case needs 61 blocks of 80 ms
LEVEL_DBFS = -12.0      # reference RMS


def db(x):
    return 10.0 ** (x / 20.0)


def write_wav(path, fs, mic, ref):
    """Stereo IEEE float WAV, format tag 3, little endian."""
    frames = np.empty((len(mic), 2), dtype="<f4")
    frames[:, 0] = mic
    frames[:, 1] = ref
    data = frames.tobytes()
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 4 + 24 + 8 + len(data)) + b"WAVE")
        f.write(b"fmt " + struct.pack("<IHHIIHH", 16, 3, 2, fs, fs * 8, 8, 32))
        f.write(b"data" + struct.pack("<I", len(data)) + data)


def pink(rng, n):
    """White noise through J. O. Smith's -3 dB/octave approximation."""
    b = [0.049922035, -0.095993537, 0.050612699, -0.004408786]
    a = [1.0, -2.494956002, 2.017265875, -0.522189400]
    x = signal.lfilter(b, a, rng.standard_normal(n + 4096))[4096:]
    return x / np.sqrt(np.mean(x ** 2))


def peaking(fs, f0, gain_db, q):
    """RBJ cookbook peaking EQ."""
    a_ = db(gain_db / 2.0)
    w = 2.0 * np.pi * f0 / fs
    alpha = np.sin(w) / (2.0 * q)
    b = [1 + alpha * a_, -2 * np.cos(w), 1 - alpha * a_]
    a = [1 + alpha / a_, -2 * np.cos(w), 1 - alpha / a_]
    return np.array(b) / a[0], np.array(a) / a[0]


def delayed(x, samples):
    out = np.zeros_like(x)
    out[samples:] = x[:len(x) - samples]
    return out


def room(fs, ref, rng):
    """Loudspeaker in a room: 3 ms, 80 Hz high-pass, +6 dB at 1 kHz, a
    reflection 7 ms later at -10 dB, -6 dB overall, and noise 40 dB down."""
    y = delayed(ref, round(0.003 * fs))
    b, a = signal.butter(2, 80.0, "highpass", fs=fs)
    y = signal.lfilter(b, a, y)
    b, a = peaking(fs, 1000.0, 6.0, 2.0)
    y = signal.lfilter(b, a, y)
    y = y + db(-10.0) * delayed(y, round(0.007 * fs))
    y = db(-6.0) * y
    return y + db(-40.0) * db(LEVEL_DBFS) * rng.standard_normal(len(y))


def make(outdir):
    os.makedirs(outdir, exist_ok=True)
    files = {}

    def save(name, fs, mic, ref):
        path = os.path.join(outdir, name)
        write_wav(path, fs, mic, ref)
        with open(path, "rb") as f:
            files[name] = hashlib.sha256(f.read()).hexdigest()

    for fs, tag in ((44100, "44k"), (48000, "48k"), (96000, "96k")):
        rng = np.random.default_rng(20261220)
        n = int(DURATION * fs)
        ref = db(LEVEL_DBFS) * pink(rng, n)
        save(f"pink_room_{tag}.wav", fs, room(fs, ref, rng), ref)

    fs = 48000
    n = int(DURATION * fs)

    # Exponential sweep 20 Hz - 20 kHz, 1 s, repeated; the microphone gets it
    # inverted, 10 ms late, through a 4 kHz low-pass.
    t = np.arange(fs) / fs
    k = np.log(20000.0 / 20.0)
    sweep = np.sin(2 * np.pi * 20.0 * (np.exp(t * k) - 1.0) / k)
    ref = db(LEVEL_DBFS) * np.tile(sweep, int(np.ceil(DURATION)))[:n]
    b, a = signal.butter(2, 4000.0, "lowpass", fs=fs)
    mic = -signal.lfilter(b, a, delayed(ref, round(0.010 * fs)))
    save("sweep_48k.wav", fs, mic, ref)

    # 1 kHz at -20 dBFS on both channels, the microphone 3 dB lower: levels,
    # peaks and the notch filter.
    tone = db(-20.0) * np.sqrt(2.0) * np.sin(2 * np.pi * 1000.0 * np.arange(n) / fs)
    save("tone_48k.wav", fs, db(-3.0) * tone, tone)

    # Noise on the microphone, silence on the reference: the transfer
    # function divides by zero; the measurement must stay finite and stable.
    rng = np.random.default_rng(7)
    save("silentref_48k.wav", fs, db(-20.0) * rng.standard_normal(n), np.zeros(n))

    # Pink noise 80 ms late: longer than the smaller FFT windows; exercises
    # the delay finder.
    rng = np.random.default_rng(11)
    ref = db(LEVEL_DBFS) * pink(rng, n)
    save("pink_late_48k.wav", fs, db(-6.0) * delayed(ref, round(0.080 * fs)), ref)

    # Microphone calibration: frequency, gain dB, phase degrees. The header
    # starts with a letter, so the loader skips it.
    calibration = [(20, -2.0, 10.0), (100, -0.5, 3.0), (1000, 0.0, 0.0),
                   (5000, 1.5, -5.0), (10000, 3.0, -12.0), (20000, -1.0, -20.0)]
    path = os.path.join(outdir, "mic_calibration.txt")
    with open(path, "w", newline="\n") as f:
        f.write("Freq\tdB\tdeg\n")
        for row in calibration:
            f.write("%g\t%g\t%g\n" % row)
    with open(path, "rb") as f:
        files["mic_calibration.txt"] = hashlib.sha256(f.read()).hexdigest()

    manifest = {
        "generator": "tools/offline-runner/make_signals.py",
        "python": sys.version.split()[0],
        "numpy": np.__version__,
        "scipy": scipy.__version__,
        "sha256": files,
    }
    with open(os.path.join(outdir, "signals.json"), "w") as f:
        json.dump(manifest, f, indent=2, sort_keys=True)
        f.write("\n")


def cases():
    """One factor at a time around the defaults of Measurement (FFT 2^14,
    Hann, LPF averaging at 0.25 Hz, no delay, no filter)."""
    full = [1, 24, 60]   # first block; first delay-finder run; settled
    out = []

    def add(name, sig, ticks=60, **settings):
        out.append({"name": name, "signal": sig, "ticks": ticks,
                    "captures": full, "settings": settings})

    p = "pink_room_48k.wav"
    add("pink48.base", p)
    for mode in ("FFT10", "FFT11", "FFT12", "FFT13", "FFT15", "FFT16", "LFT"):
        add(f"pink48.mode.{mode}", p, mode=mode)
    for window in ("Rectangular", "Hamming", "FlatTop", "BlackmanHarris", "HFT223D", "Exponental"):
        add(f"pink48.window.{window}", p, window=window)
    add("pink48.avg.Off", p, averageType="Off")
    add("pink48.avg.LPF.HalfHz", p, filtersFrequency="HalfHz")
    add("pink48.avg.LPF.OneHz", p, filtersFrequency="OneHz")
    for depth in (1, 8, 64):
        add(f"pink48.avg.FIFO.{depth}", p, averageType="FIFO", average=depth)
    add("pink48.delay.plus144", p, delay=144)
    add("pink48.delay.minus50", p, delay=-50)
    add("pink48.polarity", p, polarity=True)
    for f in ("A", "C", "Notch", "BP100", "LP200"):
        add(f"pink48.filter.{f}", p, inputFilter=f)
    add("pink48.calibration", p, calibration="mic_calibration.txt")
    add("pink48.loop", p, loop=True, referenceChanel=2)
    add("pink48.gain", p, gainDb=6.0, offsetDb=-3.0)
    add("pink48.swapped", p, dataChanel=1, referenceChanel=0)

    for tag in ("44k", "96k"):
        s = f"pink_room_{tag}.wav"
        add(f"pink{tag[:2]}.base", s)
        add(f"pink{tag[:2]}.mode.FFT16", s, mode="FFT16")
        add(f"pink{tag[:2]}.mode.LFT", s, mode="LFT")
        add(f"pink{tag[:2]}.filter.A", s, inputFilter="A")

    add("sweep48.base", "sweep_48k.wav")
    add("sweep48.avg.Off", "sweep_48k.wav", averageType="Off")
    add("sweep48.avg.FIFO.8", "sweep_48k.wav", averageType="FIFO", average=8)
    add("tone48.base", "tone_48k.wav")
    add("tone48.filter.Notch", "tone_48k.wav", inputFilter="Notch")
    add("tone48.filter.A", "tone_48k.wav", inputFilter="A")
    add("silentref48.base", "silentref_48k.wav")
    add("silentref48.mode.LFT", "silentref_48k.wav", mode="LFT")
    add("late48.base", "pink_late_48k.wav")
    add("late48.mode.FFT16", "pink_late_48k.wav", mode="FFT16")
    return {"format": 1, "cases": out}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("outdir", nargs="?")
    ap.add_argument("--cases", metavar="FILE")
    args = ap.parse_args()
    if args.cases:
        with open(args.cases, "w") as f:
            json.dump(cases(), f, indent=1)
            f.write("\n")
    if args.outdir:
        make(args.outdir)
    if not args.cases and not args.outdir:
        ap.error("give OUTDIR, --cases FILE, or both")


if __name__ == "__main__":
    main()
