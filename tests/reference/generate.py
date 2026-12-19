#!/usr/bin/env python3
"""
Generate reference data for the Open Sound Meter test suite.

    python3 tests/reference/generate.py          # rewrites tests/reference/*.json

Requires numpy and scipy (versions used are recorded in each file's "meta").
The generated JSON files are committed, so running the tests never needs
Python. Re-run this script only when a reference must change, and review the
diff: a changed reference value is a changed expectation.

Ground rules for every value below
----------------------------------
* "Reference" values come from an independent route: scipy's own filter and
  window implementations, analytic formulas from the standards, or closed-form
  statistics. Where a value is instead a *characterisation* of OSM's current
  behaviour (a model of OSM's own formulas, used to stop refactors from
  silently changing results), the section says so explicitly.
* Tolerances that depend on numerical precision are derived here, by
  simulating the float32 arithmetic OSM performs, and stored next to the
  values. Each section documents how.
"""

import json
import math
import os
import re
import sys

import numpy as np
import scipy
from scipy import signal, special

HERE = os.path.dirname(os.path.abspath(__file__))
F32 = np.float32


def meta(description):
    return {
        "generator": "tests/reference/generate.py",
        "numpy": np.__version__,
        "scipy": scipy.__version__,
        "description": description,
    }


def sig(x, digits=12):
    """Round to `digits` significant digits (keeps files small; float32 has ~7)."""
    if isinstance(x, (list, tuple, np.ndarray)):
        return [sig(v, digits) for v in x]
    x = float(x)
    if x == 0.0 or not math.isfinite(x):
        return x
    return float(f"{x:.{digits}g}")


def write(name, data):
    """Indented JSON, but each array of numbers on a single line so that
    diffs stay reviewable and files stay small."""
    text = json.dumps(data, indent=1, sort_keys=False)
    text = re.sub(r"\[\s*([-0-9.eE+,\s]*?(?:null)?[-0-9.eE+,\snul]*?)\s*\]",
                  lambda m: "[" + ",".join(p.strip() for p in m.group(1).split(",")) + "]",
                  text)
    with open(os.path.join(HERE, name), "w") as f:
        f.write(text + "\n")
    print(f"wrote {name}")


# ---------------------------------------------------------------------------
# Window functions  (src/math/windowfunction.cpp)
# ---------------------------------------------------------------------------
def windows():
    """
    OSM's WindowFunction::get(k) returns w[k] / mean(w) (coherent-gain
    normalisation), with periodic windows (z = 2*pi*k/N). Reference windows are
    scipy.signal.windows with sym=False:

      Rectangular     boxcar
      Hann            hann
      Hamming         hamming (0.54 / 0.46)
      FlatTop         general_cosine with [1, 1.930, 1.290, 0.388, 0.028]:
                      the SRS/"FTSRS" flat top OSM uses (Heinzel et al. 2002,
                      Table). NOT scipy's `flattop`, which is a different
                      flat-top window (D'Antona & Ferrero coefficients).
      BlackmanHarris  blackmanharris (4-term, 0.35875 ...)
      HFT223D         general_cosine with Heinzel et al. 2002 HFT223D
                      coefficients
      Exponental      exponential(tau = N/14, center = N//2). OSM's code uses
                      integer division N/2 for the centre, so for odd N the
                      window is centred half a sample early; the reference
                      follows that (OSM only uses power-of-two N with FFTs).

    The general_cosine coefficient lists are the published ones, not copied
    from OSM; their sign alternation is handled by scipy.
    """
    sizes = [8, 63, 1024]
    hft223d = [1.0, 1.98298997309, 1.75556083063, 1.19037717712, 0.56155440797,
               0.17296769663, 0.03233247087, 0.00324954578, 0.00013801040,
               0.00000132725]
    ftsrs = [1.0, 1.930, 1.290, 0.388, 0.028]

    def make(name, n):
        w = signal.windows
        if name == "Rectangular":
            return w.boxcar(n, sym=False)
        if name == "Hann":
            return w.hann(n, sym=False)
        if name == "Hamming":
            return w.hamming(n, sym=False)
        if name == "FlatTop":
            return w.general_cosine(n, ftsrs, sym=False)
        if name == "BlackmanHarris":
            return w.blackmanharris(n, sym=False)
        if name == "HFT223D":
            return w.general_cosine(n, hft223d, sym=False)
        if name == "Exponental":
            return w.exponential(n, center=n // 2, tau=n / 14.0, sym=False)
        raise ValueError(name)

    # Order matches enum WindowFunction::Type.
    names = ["Rectangular", "Hann", "Hamming", "FlatTop", "BlackmanHarris",
             "HFT223D", "Exponental"]
    out = {"meta": meta(windows.__doc__), "types": names, "windows": {}}
    for name in names:
        out["windows"][name] = {}
        for n in sizes:
            w = make(name, n)
            gain = float(np.mean(w))
            out["windows"][name][str(n)] = {
                "gain": sig(gain),
                "normalized": sig(w / gain),
            }
    write("windows.json", out)


# ---------------------------------------------------------------------------
# Biquad filters  (src/math/biquad.cpp, bandpass.cpp, lowpassfilter.cpp,
# notch.cpp)
# ---------------------------------------------------------------------------
def biquad_f32_impulse(b, a, n):
    """Exact emulation of math::BiQuad::operator() in float32 (direct form I,
    un-normalised a0, accumulation order as in the C++). Returns float64."""
    b0, b1, b2 = (F32(v) for v in b)
    a0, a1, a2 = (F32(v) for v in a)
    x1 = x2 = y1 = y2 = F32(0)
    zero = F32(0)
    h = np.zeros(n)
    x0 = F32(1)
    for i in range(n):
        yacc = (zero + a1 * y1) + a2 * y2
        xacc = ((zero + b0 * x0) + b1 * x1) + b2 * x2
        y0 = (xacc - yacc) / a0
        h[i] = y0
        x2, x1 = x1, x0
        y2, y1 = y1, y0
        x0 = zero
    return h


def dtft(h, f, fs):
    n = np.arange(len(h))
    return np.array([np.sum(h * np.exp(-2j * np.pi * fi / fs * n)) for fi in f])


def rbj_osm_f32(kind, f0, q, fs):
    """Coefficients as OSM computes them, in float32 (used only to derive the
    float32 error budget, never as the reference itself)."""
    w0 = F32(2 * np.pi * F32(f0) / fs)
    alpha = F32(np.sin(w0)) / (F32(2) * F32(q))
    cw = F32(np.cos(w0))
    if kind == "lowpass":
        b = [(F32(1) - cw) / F32(2), F32(1) - cw, (F32(1) - cw) / F32(2)]
    elif kind == "bandpass":
        b = [alpha, F32(0), -alpha]
    elif kind == "notch":
        b = [F32(1), F32(-2) * cw, F32(1)]
    a = [F32(1) + alpha, F32(-2) * cw, F32(1) - alpha]
    return b, a


def rbj_reference(kind, f0, q, fs):
    """Independent route to the same design: the analog prototype at the
    pre-warped frequency wa = 2 fs tan(pi f0 / fs), mapped with scipy's
    bilinear transform. This equals the RBJ "Audio EQ Cookbook" filter
    mathematically, without using its digital formulas."""
    wa = 2 * fs * np.tan(np.pi * f0 / fs)
    if kind == "lowpass":
        bs, as_ = [wa * wa], [1.0, wa / q, wa * wa]
    elif kind == "bandpass":           # constant 0 dB peak gain
        bs, as_ = [wa / q, 0.0], [1.0, wa / q, wa * wa]
    elif kind == "notch":
        bs, as_ = [1.0, 0.0, wa * wa], [1.0, wa / q, wa * wa]
    return signal.bilinear(bs, as_, fs)


def iir():
    """
    Reference: frequency response of the pre-warped bilinear transform of each
    analog prototype (scipy.signal.bilinear + freqz).
      lowpass   H(s) = 1 / (s^2 + s/Q + 1)
      bandpass  H(s) = (s/Q) / (s^2 + s/Q + 1)
      notch     H(s) = (s^2 + 1) / (s^2 + s/Q + 1)
    with s normalised to the pre-warped centre frequency.

    Tolerance: the test compares the complex response |H_osm - H_ref| at each
    frequency. OSM stores coefficients and runs the recursion in float32, so a
    perfect implementation still deviates. The script emulates that float32
    arithmetic exactly (biquad_f32_impulse), measures the largest deviation over
    the test frequencies, and sets tolerance = 2 x that + 1e-6. The factor 2
    covers different rounding on other compilers/CPUs (e.g. fused multiply-add
    on ARM).

    The first nine configurations are the input filters Measurement uses
    (Notch 1 kHz Q3, BandPass 100 Hz Q5, LowPass 200 Hz Q0.5) at common rates.
    """
    configs = []
    for fs in (44100, 48000, 96000):
        configs += [("notch", 1000.0, 3.0, fs), ("bandpass", 100.0, 5.0, fs),
                    ("lowpass", 200.0, 0.5, fs)]
    configs += [("bandpass", 1000.0, 0.7, 48000), ("lowpass", 10000.0, 0.7071, 48000),
                ("notch", 60.0, 10.0, 48000), ("lowpass", 20.0, 0.7071, 96000)]
    out = {"meta": meta(iir.__doc__), "configs": []}
    for kind, f0, q, fs in configs:
        # Test frequencies: 1/12 octave from 10 Hz to 0.45 fs, plus f0.
        f = 10 * 2 ** (np.arange(0, 12 * np.log2(0.45 * fs / 10)) / 12)
        f = np.unique(np.append(f, f0))
        bz, az = rbj_reference(kind, f0, q, fs)
        _, h_ref = signal.freqz(bz, az, worN=f, fs=fs)
        # Impulse length: 40 time constants of the slowest pole, >= 4096.
        poles = np.roots(az)
        r = np.max(np.abs(poles))
        n = int(max(4096, 40 / max(1e-12, -np.log(r))))
        if n > 200000:
            raise RuntimeError("impulse too long")
        b32, a32 = rbj_osm_f32(kind, f0, q, fs)
        h32 = biquad_f32_impulse(b32, a32, n)
        dev = np.max(np.abs(dtft(h32, f, fs) - h_ref))
        out["configs"].append({
            "kind": kind, "frequency": f0, "q": q, "sampleRate": fs,
            "impulseLength": n,
            "frequencies": sig(f),
            "re": sig(h_ref.real), "im": sig(h_ref.imag),
            "float32Deviation": sig(dev, 4),
            "tolerance": sig(2 * dev + 1e-6, 4),
        })
        print(f"  iir {kind:8s} {f0:7.1f} Hz Q{q:<6} @{fs}: n={n:6d} f32 dev={dev:.2e}")
    write("iir_filters.json", out)


# ---------------------------------------------------------------------------
# Frequency weighting  (src/math/weighting.cpp)
# ---------------------------------------------------------------------------
NOMINAL = [10, 12.5, 16, 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250,
           315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000,
           5000, 6300, 8000, 10000, 12500, 16000, 20000]

# IEC 61672-1:2013 Table 3, design goals (dB). Cross-checked below against the
# Annex E closed form and against the python-acoustics transcription
# (acoustics/data/iec_61672_1_2013.csv), with which it agrees exactly.
TABLE_A = [-70.4, -63.4, -56.7, -50.5, -44.7, -39.4, -34.6, -30.2, -26.2, -22.5,
           -19.1, -16.1, -13.4, -10.9, -8.6, -6.6, -4.8, -3.2, -1.9, -0.8, 0.0,
           0.6, 1.0, 1.2, 1.3, 1.2, 1.0, 0.5, -0.1, -1.1, -2.5, -4.3, -6.6, -9.3]
TABLE_C = [-14.3, -11.2, -8.5, -6.2, -4.4, -3.0, -2.0, -1.3, -0.8, -0.5, -0.3,
           -0.2, -0.1, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.1, -0.2,
           -0.3, -0.5, -0.8, -1.3, -2.0, -3.0, -4.4, -6.2, -8.5, -11.2]
# IEC 60651:1979 / ANSI S1.4-1983 B-weighting (B was dropped from IEC 61672).
# Cross-checked below against its closed form (extra real pole at 158.5 Hz).
TABLE_B = [-38.2, -33.2, -28.5, -24.2, -20.4, -17.1, -14.2, -11.6, -9.3, -7.4,
           -5.6, -4.2, -3.0, -2.0, -1.3, -0.8, -0.5, -0.3, -0.1, 0.0, 0.0, 0.0,
           0.0, -0.1, -0.2, -0.4, -0.7, -1.2, -1.9, -2.9, -4.3, -6.1, -8.4, -11.1]
# IEC 61672-1:2013 Table 3, class 1 acceptance limits (upper, lower) in dB,
# None = -infinity. NOTE: transcribed without access to the standard text in
# the environment that generated this file; verify against your copy.
CLASS1 = [(3.0, None), (2.5, None), (2.0, -4.0), (2.0, -2.0), (2.0, -1.5),
          (1.5, -1.5)] + [(1.0, -1.0)] * 14 + [(0.7, -0.7)] + [(1.0, -1.0)] * 6 + \
         [(1.5, -1.5), (1.5, -2.0), (1.5, -2.5), (2.0, -3.0), (2.0, -5.0),
          (2.5, -16.0), (3.0, None)]

F1, F2, F3, F4, F5 = 20.598997, 107.65265, 737.86223, 12194.217, 158.48932


def analog_weighting(curve, f):
    """IEC 61672-1 Annex E (A, C) and IEC 60651 (B) closed forms."""
    f2 = f * f
    if curve == "A":
        r = F4**2 * f2**2 / ((f2 + F1**2) * np.sqrt((f2 + F2**2) * (f2 + F3**2)) * (f2 + F4**2))
        return 20 * np.log10(r) + 2.000
    if curve == "B":
        r = F4**2 * f * f2 / ((f2 + F1**2) * np.sqrt(f2 + F5**2) * (f2 + F4**2))
        return 20 * np.log10(r) + 0.17
    if curve == "C":
        r = F4**2 * f2 / ((f2 + F1**2) * (f2 + F4**2))
        return 20 * np.log10(r) + 0.062
    return np.zeros_like(f)


def osm_weighting_sections(curve, fs):
    """Model of OSM's own discretisation (Weighting::WeghtingFilter::calculate),
    in double, then rounded to float32 as stored in BiQuad::m_a/m_b. This is a
    CHARACTERISATION of current behaviour, used only by the regression check;
    the conformance check uses the published tables."""
    def section(freq, mode, numerator=0.5 / np.pi):
        T = 1.0 / fs
        w = 2 * np.pi * freq
        w = 2 * fs * np.arctan(w / (2 * fs))
        if mode == "exp":
            return [1.0, -1.0, 0.0], [1.0, -math.pow(math.e, -w * T), 0.0]
        k = math.pow(math.e, -w * T)
        g = k * T
        wn = 2 * np.pi * numerator
        wn = 2 * fs * np.arctan(wn / (2 * fs))
        g *= wn
        return [0.0, g, -g], [1.0, -2 * k, k * k]

    # Same order as Weighting::operator(): filter1, filter4, then 2+3 (A) or 5 (B).
    secs = [section(20.598997, "texp", 12194.217), section(12194.217, "texp", 12194.217)]
    if curve == "A":
        secs += [section(107.65265, "exp"), section(737.86223, "exp")]
    if curve == "B":
        secs += [section(158.489032, "exp")]
    secs = [([F32(v) for v in b], [F32(v) for v in a]) for b, a in secs]
    # Weighting::updateCoefficients(): gain for 0 dB at 1 kHz at this sample
    # rate, from the float32 coefficients, computed in double, stored as float.
    z1 = np.exp(-2j * np.pi * 1000.0 / fs)
    mag = 1.0
    for b, a in secs:
        num = float(b[0]) + (float(b[1]) + float(b[2]) * z1) * z1
        den = float(a[0]) + (float(a[1]) + float(a[2]) * z1) * z1
        mag *= abs(num / den)
    gain = F32(1.0 / mag)
    return gain, secs


def weighting():
    """
    Conformance: OSM's response at the exact base-10 third-octave frequencies
    f = 1000 * 10^(n/10), n = -20..13, compared with the published tables
    (TABLE_A/B/C, Z = 0 dB). Tolerance: IEC 61672-1:2013 class 1 acceptance
    limits at each frequency (the standard's own pass/fail criterion for a
    deviation from the design goal).

    Characterisation: OSM's response compared with a double-precision model of
    its own discretisation (osm_weighting_sections). Tolerance: 2 x the
    deviation a float32 emulation of the recursion shows + 0.001 dB.
    """
    exact = 1000 * 10 ** (np.arange(-20, 14) / 10.0)
    tables = {"A": TABLE_A, "B": TABLE_B, "C": TABLE_C}
    for curve, table in tables.items():
        formula = analog_weighting(curve, exact)
        worst = np.max(np.abs(np.array(table) - formula))
        if worst > 0.051:
            sys.exit(f"table {curve} disagrees with its closed form by {worst:.3f} dB")
        print(f"  weighting table {curve}: max |table - closed form| = {worst:.3f} dB")
    out = {
        "meta": meta(weighting.__doc__),
        "nominal": NOMINAL,
        "exact": sig(exact),
        "tables": {"A": TABLE_A, "B": TABLE_B, "C": TABLE_C, "Z": [0.0] * len(NOMINAL)},
        "class1Upper": [u for u, _ in CLASS1],
        "class1Lower": [l for _, l in CLASS1],
        "class1Note": "IEC 61672-1:2013 Table 3 class 1 acceptance limits, transcribed; "
                      "not machine-verified against the standard",
        "characterization": {},
    }
    for fs in (44100, 48000, 96000):
        f = exact[exact < 0.47 * fs]
        n = 1 << 15 if fs < 60000 else 1 << 16
        out["characterization"][str(fs)] = {}
        for curve in "ABC":
            gain, secs = osm_weighting_sections(curve, fs)
            h_model = np.full(len(f), float(gain), dtype=complex)
            for b, a in secs:
                _, hh = signal.freqz(np.array(b, dtype=float), np.array(a, dtype=float), worN=f, fs=fs)
                h_model *= hh
            model_db = 20 * np.log10(np.abs(h_model))
            # float32 emulation of the cascade: gain * x, then each section.
            x = np.zeros(n, dtype=np.float32)
            x[0] = gain * F32(1)
            for b, a in secs:
                x = biquad_f32_cascade(b, a, x)
            emu_db = 20 * np.log10(np.abs(dtft(x.astype(float), f, fs)))
            dev = float(np.max(np.abs(emu_db - model_db)))
            out["characterization"][str(fs)][curve] = {
                "frequencies": sig(f),
                "dB": sig(model_db, 9),
                "float32DeviationDb": sig(dev, 4),
                "toleranceDb": sig(2 * dev + 0.001, 4),
            }
            print(f"  weighting {curve} @{fs}: f32 dev {dev:.4f} dB")
    write("weighting.json", out)


def biquad_f32_cascade(b, a, x):
    """Run a float32 BiQuad (as in biquad.cpp) over an input array."""
    b0, b1, b2 = b
    a0, a1, a2 = a
    zero = F32(0)
    x1 = x2 = y1 = y2 = zero
    y = np.zeros(len(x), dtype=np.float32)
    for i in range(len(x)):
        x0 = x[i]
        yacc = (zero + a1 * y1) + a2 * y2
        xacc = ((zero + b0 * x0) + b1 * x1) + b2 * x2
        y0 = (xacc - yacc) / a0
        y[i] = y0
        x2, x1 = x1, x0
        y2, y1 = y1, y0
    return y


# ---------------------------------------------------------------------------
# FilterSource  (src/source/filtersource.cpp) - issue #124
# ---------------------------------------------------------------------------
def filtersource():
    """
    FilterSource evaluates analog transfer functions at the FFT bin
    frequencies f_i = i * fs / N (FFT14: N = 16384, fs = 48 kHz). References:

      Butterworth LPF/HPF   scipy.signal.butter(n, 2 pi fc, analog=True, 'zpk')
      Linkwitz-Riley        Butterworth of order n/2, squared
      Bessel LPF/HPF        scipy.signal.bessel(n, 2 pi fc, analog=True,
                            norm='mag')  (-3 dB at fc)
      BPF                   (s/Q) / (s^2 + s/Q + 1)
      Notch                 (s^2 + 1) / (s^2 + s/Q + 1)
      Peak                  (s^2 + s A/Q + 1) / (s^2 + s/(A Q) + 1), A = 10^(g/40)
      Low/High shelf        RBJ Audio EQ Cookbook analog prototypes
      APF order 2           (s - 1)/(s + 1): OSM names all-pass filters by the
                            crossover order they compensate; an LR2 crossover
                            sums to this first-order all-pass. Sign follows
                            OSM's convention (HP - LP).
      APF order 4           (s^2 - s/Q + 1) / (s^2 + s/Q + 1)
    with s = j f / fc. Values are evaluated in double from poles/zeros.

    Tolerance (in the test): relative 1e-4 on |H| and 1e-4 rad on phase, where
    |H_ref| >= 1e-30. A float32 evaluation of these polynomials has relative
    error ~1e-6 (a few ulp per factor); 1e-4 leaves 100x margin while still
    catching any formula change. The 1e-30 floor keeps comparisons inside
    float32's normal range.
    """
    fs, n = 48000, 16384
    idx = np.unique(np.round(np.logspace(0, np.log10(n // 2 - 1), 90)).astype(int))
    f = idx * fs / n
    w = 2 * np.pi * f

    def zpk_eval(z, p, k):
        _, h = signal.freqs_zpk(z, p, k, worN=w)
        return h

    def butter(order, fc, btype):
        return zpk_eval(*signal.butter(order, 2 * np.pi * fc, btype, analog=True, output="zpk"))

    def bessel(order, fc, btype):
        return zpk_eval(*signal.bessel(order, 2 * np.pi * fc, btype, analog=True,
                                       norm="mag", output="zpk"))

    def proto(kind, fc, q, g, order):
        s = 1j * f / fc
        a = 10 ** (g / 40)
        if kind == "BPF":
            return (s / q) / (s * s + s / q + 1)
        if kind == "Notch":
            return (s * s + 1) / (s * s + s / q + 1)
        if kind == "Peak":
            return (s * s + s * a / q + 1) / (s * s + s / (a * q) + 1)
        if kind == "LowShelf":
            return a * (s * s + np.sqrt(a) / q * s + a) / (a * s * s + np.sqrt(a) / q * s + 1)
        if kind == "HighShelf":
            return a * (a * s * s + np.sqrt(a) / q * s + 1) / (s * s + np.sqrt(a) / q * s + a)
        if kind == "APF":
            if order == 2:
                return (s - 1) / (s + 1)
            return (s * s - s / q + 1) / (s * s + s / q + 1)
        raise ValueError(kind)

    # Meta::Filter::Type enum values
    T = {"ButterworthLPF": 0, "ButterworthHPF": 1, "LinkwitzRileyLPF": 2,
         "LinkwitzRileyHPF": 3, "BesselLPF": 4, "BesselHPF": 5, "APF": 6,
         "Peak": 7, "HighShelf": 8, "LowShelf": 9, "Notch": 10, "BPF": 11}
    q0 = 1 / math.sqrt(2)
    configs = []
    for fc in (40.0, 1000.0):
        for order in range(1, 11):
            configs.append(("ButterworthLPF", order, fc, q0, 0.0, butter(order, fc, "low")))
            configs.append(("ButterworthHPF", order, fc, q0, 0.0, butter(order, fc, "high")))
        for order in (2, 4, 6, 8, 10):
            configs.append(("LinkwitzRileyLPF", order, fc, q0, 0.0, butter(order // 2, fc, "low") ** 2))
            configs.append(("LinkwitzRileyHPF", order, fc, q0, 0.0, butter(order // 2, fc, "high") ** 2))
        for order in range(1, 7):
            configs.append(("BesselLPF", order, fc, q0, 0.0, bessel(order, fc, "low")))
            configs.append(("BesselHPF", order, fc, q0, 0.0, bessel(order, fc, "high")))
    for kind, order, fc, q, g in [("APF", 2, 1000.0, q0, 0.0), ("APF", 4, 1000.0, q0, 0.0),
                                  ("APF", 4, 200.0, 2.0, 0.0),
                                  ("BPF", 1, 1000.0, q0, 0.0), ("BPF", 1, 250.0, 4.0, 0.0),
                                  ("Peak", 1, 1000.0, 2.0, 6.0), ("Peak", 1, 3000.0, 0.5, -12.0),
                                  ("HighShelf", 1, 4000.0, q0, 6.0), ("HighShelf", 1, 2000.0, q0, -6.0),
                                  ("LowShelf", 1, 100.0, q0, 6.0), ("LowShelf", 1, 300.0, q0, -9.0),
                                  ("Notch", 1, 1000.0, q0, 0.0), ("Notch", 1, 60.0, 10.0, 0.0)]:
        configs.append((kind, order, fc, q, g, proto(kind, fc, q, g, order)))

    out = {
        "meta": meta(filtersource.__doc__),
        "sampleRate": fs, "fftSize": n, "mode": "FFT14",
        "binIndices": idx.tolist(),
        "configs": [],
    }
    for kind, order, fc, q, g, h in configs:
        out["configs"].append({
            "type": kind, "typeId": T[kind], "order": order,
            "cornerFrequency": fc, "q": sig(q), "gain": g,
            "re": sig(h.real), "im": sig(h.imag),
        })

    # Impulse response check (BW LPF order 4, 1 kHz): the correct real impulse
    # for the sampled spectrum is irfft of H at bins 0..N/2.
    fr = np.arange(n // 2 + 1) * fs / n
    _, h_full = signal.freqs_zpk(*signal.butter(4, 2 * np.pi * 1000.0, "low", analog=True,
                                                output="zpk"), worN=2 * np.pi * fr)
    ir = np.fft.irfft(h_full, n)
    out["impulse"] = {
        "type": "ButterworthLPF", "typeId": 0, "order": 4, "cornerFrequency": 1000.0,
        "description": "irfft of H(f_i), i = 0..N/2; sample n=0 is t=0. "
                       "Values for n = -64..1023 (negative n wraps).",
        "first": -64,
        "values": sig(np.concatenate([ir[-64:], ir[:1024]])),
        "tolerance": 1e-4,
        "toleranceNote": "absolute, relative to a peak of ~0.06: float32 inverse FFT of "
                         "16384 bins has error ~1e-6; the Nyquist-bin handling can differ "
                         "by |H(fs/2)|/N < 1e-8 for this low-pass",
    }
    write("filtersource.json", out)


# ---------------------------------------------------------------------------
# Coherence  (src/math/coherence.cpp)
# ---------------------------------------------------------------------------
def coherence():
    """
    For D averaged frames of independent complex-Gaussian bins with true
    coherence 0, gamma^2 follows Beta(1, D-1) (Carter 1987), so
        E[gamma] = Gamma(D) Gamma(3/2) / Gamma(D + 1/2),  E[gamma^2] = 1/D.
    For two signals A and B = A + N with independent N of equal power, the true
    gamma = sqrt(1/2); the expected estimate for D averages is computed by
    Monte Carlo (fixed seed, 50 000 trials; Monte Carlo error ~3e-4).
    The test averages gamma over many bins and allows +-4 standard errors.
    """
    D = 64
    e_null = math.exp(special.gammaln(D) + special.gammaln(1.5) - special.gammaln(D + 0.5))
    sd_null = math.sqrt(1.0 / D - e_null ** 2)
    rng = np.random.default_rng(20261219)
    trials = 50000
    est = []
    for _ in range(trials // 5000):
        a = rng.standard_normal((5000, D)) + 1j * rng.standard_normal((5000, D))
        noise = rng.standard_normal((5000, D)) + 1j * rng.standard_normal((5000, D))
        b = a + noise
        crm = np.abs(np.sum(np.conj(b) * a, axis=1))
        g = crm / np.sqrt(np.sum(np.abs(a) ** 2, axis=1) * np.sum(np.abs(b) ** 2, axis=1))
        est.append(g)
    est = np.concatenate(est)
    write("coherence.json", {
        "meta": meta(coherence.__doc__),
        "depth": D,
        "null": {"mean": sig(e_null), "sd": sig(sd_null)},
        "halfPower": {"true": sig(math.sqrt(0.5)), "mean": sig(est.mean(), 6), "sd": sig(est.std(), 6)},
    })


# ---------------------------------------------------------------------------
# Generators  (src/generator/whitenoise.cpp, pinknoise.cpp)
# ---------------------------------------------------------------------------
def generators():
    """
    Spectra are estimated in the test with a Welch average (Hann, N = 4096, no
    overlap, M = 1024 segments = 2^22 samples at 48 kHz) and compared per
    octave band (centres 1000 * 2^k Hz, edges at centre * 2^(+-1/2)).

    White noise: uniform on [-1, 1), variance 1/3, so the one-sided PSD is
    2/(3 fs) at every frequency.

    Pink noise: OSM implements the Voss-McCartney algorithm with 12 rows plus
    one white term. Row k (k = 0..11) holds an independent uniform value for
    L_k = 2^(k+1) samples. A zero-order hold of length L has autocorrelation
    sigma^2 (1 - |m|/L)+, i.e. spectrum (sigma^2 / L) (sin(pi nu L)/sin(pi nu))^2.
    The rows are independent, so the exact expected spectrum is
        S(nu) = c^2 sigma^2 [1 + sum_k (1/L_k)(sin(pi nu L_k)/sin(pi nu))^2],
    sigma^2 = 2^48/12 (24-bit signed uniform), c = 1/(13 * 2^23). The expected
    Welch value per bin is S convolved with the Hann spectral window,
    integrated numerically here.

    Statistical tolerance: each bin estimate is an average of M scaled
    chi^2(2) variables; adjacent Hann bins are correlated (rho_1 = 4/9,
    rho_2 = 1/36 for the power estimates). The variance of a band mean is
    computed exactly from these, and the test allows 4.5 standard deviations
    (two-sided false-alarm probability < 1e-5 per band).
    """
    fs, n, M = 48000.0, 4096, 1024
    centres = [1000.0 * 2 ** k for k in range(-5, 5)]       # 31.25 Hz .. 16 kHz
    k_all = np.arange(n // 2 + 1)
    fk = k_all * fs / n

    w = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / n)
    w2 = w * w
    W2 = np.fft.fft(w2)
    rho = np.abs(W2[:4]) ** 2 / np.abs(W2[0]) ** 2          # rho_0 = 1, rho_1, rho_2

    def band_stats(expected_bins):
        """Return band-mean expectation and its standard deviation (dB)."""
        e = np.asarray(expected_bins)
        B = len(e)
        var = 0.0
        for i in range(B):
            for j in range(B):
                d = abs(i - j)
                if d < len(rho):
                    var += e[i] * e[j] * rho[d]
        var /= (B * B * M)
        mean = e.mean()
        return mean, 10 / math.log(10) * math.sqrt(var) / mean

    bands = []
    for c in centres:
        lo, hi = c / math.sqrt(2), c * math.sqrt(2)
        sel = k_all[(fk >= lo) & (fk < hi)]
        bands.append((c, int(sel[0]), int(sel[-1])))

    # White
    white_psd = 2.0 / (3.0 * fs)
    white = []
    for c, k0, k1 in bands:
        mean, sd = band_stats([white_psd] * (k1 - k0 + 1))
        white.append({"centre": c, "firstBin": k0, "lastBin": k1,
                      "psd": sig(mean), "toleranceDb": sig(4.5 * sd, 4)})

    # Pink: exact spectrum of OSM's Voss-McCartney generator
    c_scale = 1.0 / (13 * 2 ** 23)
    sigma2 = 2.0 ** 48 / 12.0

    def S(nu):  # two-sided, per cycle/sample
        total = np.ones_like(nu)
        for k in range(12):
            L = 2 ** (k + 1)
            total += L * (np.sinc(nu * L) / np.sinc(nu)) ** 2
        return c_scale ** 2 * sigma2 * total

    def dirichlet(x):
        """sum_{m=0}^{n-1} exp(-2 pi j x m), closed form."""
        s = np.sin(np.pi * x)
        small = np.abs(s) < 1e-12
        ratio = np.where(small, float(n), np.sin(np.pi * x * n) / np.where(small, 1.0, s))
        return ratio * np.exp(-1j * np.pi * x * (n - 1))

    def hann_spectrum(d):
        """DTFT of the periodic Hann window 0.5 - 0.5 cos(2 pi m / n)."""
        return 0.5 * dirichlet(d) - 0.25 * dirichlet(d - 1.0 / n) - 0.25 * dirichlet(d + 1.0 / n)

    grid_per_bin = 64

    # Self-check of the numerical integration: a flat spectrum S = 1 must give
    # exactly the white-noise Welch value 2 / fs (window energy captured).
    nu = (100 + np.arange(-16 * grid_per_bin, 16 * grid_per_bin + 1) / grid_per_bin) / n
    flat = 2.0 / (np.sum(w2) * fs) * np.trapezoid(np.abs(hann_spectrum(nu - 100 / n)) ** 2, nu)
    if abs(flat * fs / 2.0 - 1.0) > 1e-5:
        sys.exit(f"Welch integration self-check failed: {flat * fs / 2.0}")

    pink = []
    pink_expected = []
    for c, k0, k1 in bands:
        e_bins = []
        for k in range(k0, k1 + 1):
            nu = (k + np.arange(-16 * grid_per_bin, 16 * grid_per_bin + 1) / grid_per_bin) / n
            Wd = hann_spectrum(nu - k / n)
            integrand = S(np.abs(nu)) * np.abs(Wd) ** 2
            integral = np.trapezoid(integrand, nu)
            e_bins.append(2.0 / (np.sum(w2) * fs) * integral)
        mean, sd = band_stats(e_bins)
        pink_expected.append(mean)
        pink.append({"centre": c, "firstBin": k0, "lastBin": k1,
                     "psd": sig(mean), "toleranceDb": sig(4.5 * sd, 4)})
        print(f"  pink band {c:7.1f} Hz: {10*np.log10(mean):8.3f} dB/Hz  4.5sd={4.5*sd:.3f} dB")

    # Slope of band-mean PSD versus octave over 62.5 Hz .. 8 kHz
    sel = [i for i, (c, _, _) in enumerate(bands) if 60 < c < 9000]
    x = np.log2([bands[i][0] for i in sel])
    y = 10 * np.log10([pink_expected[i] for i in sel])
    slope = np.polyfit(x, y, 1)[0]
    # Standard deviation of the (unweighted) least-squares slope, from the
    # per-band sd in dB; octave bands share no bins, so they are treated as
    # independent: var = sum((x - mean x)^2 sd^2) / Sxx^2.
    sds = np.array([pink[i]["toleranceDb"] / 4.5 for i in sel])
    dx = x - x.mean()
    slope_sd = math.sqrt(np.sum(dx ** 2 * sds ** 2)) / np.sum(dx ** 2)
    deviation = y - np.polyval(np.polyfit(x, y, 1), x)

    # Mean-square statistics (Gaussian approximation, conservative for the
    # lighter-tailed uniform/Voss output).
    N = M * n
    lags = np.arange(-4096, 4097)
    R = (np.abs(lags) == 0).astype(float)
    for k in range(12):
        L = 2 ** (k + 1)
        R += np.clip(1 - np.abs(lags) / L, 0, None)
    R *= c_scale ** 2 * sigma2
    pink_ms = R[4096]
    pink_ms_rel_sd = math.sqrt(2.0 / N * np.sum(R ** 2)) / pink_ms
    white_ms_rel_sd = math.sqrt((1 / 5 - 1 / 9) / N) / (1 / 3)

    write("generators.json", {
        "meta": meta(generators.__doc__),
        "sampleRate": fs, "fftSize": n, "segments": M, "samples": N,
        "white": {"bands": white, "meanSquare": sig(1 / 3),
                  "meanSquareToleranceDb": sig(4.5 * 10 / math.log(10) * white_ms_rel_sd, 4)},
        "pink": {"bands": pink, "meanSquare": sig(pink_ms),
                 "meanSquareToleranceDb": sig(4.5 * 10 / math.log(10) * pink_ms_rel_sd, 4),
                 "slopeDbPerOctave": sig(slope, 6),
                 "slopeSd": sig(slope_sd, 4),
                 "idealSlope": sig(-10 * math.log10(2), 6),
                 "deviationFromLineDb": sig(deviation, 4)},
    })
    print(f"  pink slope {slope:.4f} dB/oct (ideal {-10*math.log10(2):.4f}), sd {slope_sd:.4f}")


# ---------------------------------------------------------------------------
# Log ("LTW") transform bin frequencies  (FourierTransform::prepareLog)
# ---------------------------------------------------------------------------
def fft_log():
    """
    CHARACTERISATION: the 264 bin centre frequencies of OSM's log-time-window
    transform at 48 kHz, reproduced from prepareLog()'s integer arithmetic with
    float32 where the C++ uses float. Each bin has an integer number of cycles
    (offset) in an integer window length (N). Different libm pow()
    implementations can move a truncation by one, so the test allows a
    relative difference of 1/offset + 1/N per bin.

    windowLength (N) and cycles (offset) are written as well: the tone test
    derives its per-bin float32 error bound from them (see
    tst_fouriertransform.cpp). They are not compared with OSM directly.
    """
    sr = 48000
    ppo, octaves = 24, 11
    start_window = 2 ** 16
    start_offset = 1344000 // sr
    w_factor = F32(np.power(F32(10.0), F32(1.0 / (-octaves * ppo / 2.5))))
    f_factor = F32(np.power(F32(1000.0), F32(1.0) / F32(ppo * octaves)))
    wf = float(w_factor)
    wff = float(F32(w_factor * f_factor))
    freqs, tol, lengths, cycles = [], [], [], []
    for i in range(ppo * octaves):
        N = int(start_window * wf ** i)
        offset = int(start_offset * wff ** i)
        fr = F32(F32(offset) / F32(N))
        freqs.append(float(F32(sr) * fr))
        tol.append(1.0 / offset + 1.0 / N)
        lengths.append(N)
        cycles.append(offset)
    write("fft_log.json", {
        "meta": meta(fft_log.__doc__),
        "sampleRate": sr, "frequencies": sig(freqs, 9), "relativeTolerance": sig(tol, 4),
        "windowLength": lengths, "cycles": cycles,
    })


if __name__ == "__main__":
    windows()
    iir()
    weighting()
    filtersource()
    coherence()
    generators()
    fft_log()
