# `.osm` fixtures written by OSM 1.5.2

Files as Open Sound Meter 1.5.2 saves them, for the loader tests of Phase 4
(docs/ARCHITECTURE.md §6, docs/PLAN.md §1.2 step 5). They were written by the
Qt 5 build of the offline runner from branch `tests-ci`, which is OSM 1.5.2's
engine with no change. They are generated data under this repository's licence,
GPL-3.0-or-later.

| File | What it holds |
|---|---|
| `session.osm` | A session (`"type": "sourcelsist"`) with every item type: a Measurement (FFT 2¹², Hamming, LPF 0.5 Hz, delay 144 samples, polarity inverted, gain +3 dB, offset −1.5 dB, A-weighted input, a calibration file); two snapshots (Stored) of it, after 12 and 30 ticks; a Union (dB difference of the two); a Filter (Linkwitz-Riley high-pass, order 4, 80 Hz, inverted); a Windowing of the second snapshot; a StandardLine (A weighting, 70 phon); a Group holding a snapshot of a log-frequency (LFT) measurement and a StandardLine; an Equalizer with a peak and a high-shelf filter. |
| `stored.osm` | One snapshot (`"type": "stored"`): the LFT snapshot from the group. |
| `equalizer.osm` | One equaliser (`"type": "Equalizer"`): the one from the session. |
| `roundtrip.json` | What changes when OSM 1.5.2 opens these files and saves them again (below). |

The measurements ran on `pink_room_48k.wav` from `tools/offline-runner/make_signals.py`,
through a real `Measurement` as the runner feeds it (tools/offline-runner/README.md).
Only snapshots carry data: `ftdata` (frequency, module, magnitude, phase in
radians, coherence, peakSquared, meanSquared per bin) and `impulse` (time in ms,
value). The other items save their settings. UUIDs, colours, the snapshots'
names and the date in their notes are as the engine made them.

## Round trip

OSM does not give back every value when it opens a file and saves it again. A
snapshot keeps its phase as a complex number: it saves the angle, and on loading
builds a unit vector from it, so `arg(polar(x))` can differ from `x` in the last
bit of a float. In these files that happens to 23 phase values of the LFT
snapshot, by one float ulp (1.19e-7 rad) each. The FFT snapshots come back
exact, because a measurement's FFT phase has already been through the same
conversion. `roundtrip.json` lists those 23 values as they are after the round
trip.

```sh
offline-runner --check-fixtures tests/fixtures/osm-1.5.2
```

opens each file with `SourceList::load()`, serialises what was loaded the way
the file was written, and requires exactly the changes in `roundtrip.json`, to
the bit, and nothing else: no key lost or added, no other value changed. The Qt
6 engine passes. CI runs it on Linux; the 23 values depend on the C library's
`sinf`, `cosf` and `atan2f`, so on macOS and Windows other values may move by
an ulp.

## Remaking them

Only from `tests-ci`, and with approval: these files are the expectation.

```sh
/tmp/build-runner-qt5/offline-runner --signals /tmp/signals --fixtures tests/fixtures/osm-1.5.2
```

(The Qt 5 build is described in tools/offline-runner/README.md.) The new files
differ in UUIDs, names and dates even when nothing else changed.
