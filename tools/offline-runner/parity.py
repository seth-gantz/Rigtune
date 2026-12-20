#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Reduce and compare offline-runner results (docs/PLAN.md §1.2).

    parity.py reduce RUN.json SIGNALS_DIR -o REFERENCE.json
        Keep what is committed: per capture, the array sizes, the delay
        estimate, a SHA-256 of every array, a few sampled values, and the
        hashes of the input signals.

    parity.py check-signals REFERENCE.json SIGNALS_DIR
        Fail unless the generated signals are the ones the reference used.

    parity.py compare REFERENCE.json RUN.json
        Bit-exact comparison: every case, capture and array must hash the
        same. Prints the first differences.

    parity.py diff RUN_A.json DUMP_A RUN_B.json DUMP_B
        For two runs written with --dump: per array, the number of values
        that differ and the largest absolute difference.

Standard library only.
"""

import argparse
import hashlib
import json
import math
import os
import struct
import sys


def load(path):
    with open(path) as f:
        return json.load(f)


def signal_hashes(signal_dir):
    with open(os.path.join(signal_dir, "signals.json")) as f:
        manifest = json.load(f)
    return manifest["sha256"], {k: manifest[k] for k in ("numpy", "scipy", "python")}


def f32(value):
    """Shortest decimal that reads back as the same float32."""
    if isinstance(value, str):          # "nan", "inf", "-inf"
        return value
    bits = struct.pack("<f", value)
    for digits in range(1, 10):
        text = "%.*g" % (digits, value)
        if struct.pack("<f", float(text)) == bits:
            return float(text)
    return value


# Sampled values are kept for every array except the two axes, which are
# fixed by the size, the sample rate and the mode (their hashes are kept).
AXES = ("frequency", "impulseTime")


def cmd_reduce(args):
    run = load(args.run)
    hashes, versions = signal_hashes(args.signals)
    for name, digest in hashes.items():
        with open(os.path.join(args.signals, name), "rb") as f:
            if hashlib.sha256(f.read()).hexdigest() != digest:
                sys.exit(f"{name} does not match signals.json")
    cases = {}
    for case in run["cases"]:
        if not case["repeatable"]:
            sys.exit(f"{case['name']} was not repeatable; refusing to record it")
        captures = {}
        for cap in case["captures"]:
            captures[str(cap["tick"])] = {
                "frequencyDomainSize": cap["frequencyDomainSize"],
                "timeDomainSize": cap["timeDomainSize"],
                "estimated": cap["estimated"],
                "estimatedDelta": cap["estimatedDelta"],
                "sha256": {k: a["sha256"] for k, a in cap["arrays"].items()},
                "values": {k: [f32(v) for v in a["values"]]
                           for k, a in cap["arrays"].items() if k not in AXES},
            }
        cases[case["name"]] = {"signal": case["signal"], "captures": captures}
    out = {
        "format": 1,
        "producedBy": {k: run[k] for k in ("qt", "compiler", "arch")},
        "signalGenerator": versions,
        "signals": hashes,
        "cases": cases,
    }
    with open(args.output, "w") as f:
        # One capture per line keeps the file reviewable and diffs small.
        f.write("{\n")
        head = {k: out[k] for k in ("format", "producedBy", "signalGenerator", "signals")}
        for k, v in head.items():
            f.write(f" {json.dumps(k)}: {json.dumps(v, sort_keys=True)},\n")
        f.write(' "cases": {\n')
        names = sorted(cases)
        for i, name in enumerate(names):
            case = cases[name]
            f.write(f"  {json.dumps(name)}: {{\"signal\": {json.dumps(case['signal'])}, \"captures\": {{\n")
            ticks = sorted(case["captures"], key=int)
            for j, tick in enumerate(ticks):
                sep = "," if j + 1 < len(ticks) else ""
                f.write(f"   {json.dumps(tick)}: {json.dumps(case['captures'][tick], sort_keys=True)}{sep}\n")
            f.write("  }}" + ("," if i + 1 < len(names) else "") + "\n")
        f.write(" }\n}\n")


def cmd_check_signals(args):
    ref = load(args.reference)
    bad = 0
    for name, digest in ref["signals"].items():
        path = os.path.join(args.signals, name)
        try:
            with open(path, "rb") as f:
                got = hashlib.sha256(f.read()).hexdigest()
        except OSError as e:
            print(f"{name}: {e}")
            bad += 1
            continue
        if got != digest:
            print(f"{name}: sha256 {got}, reference {digest}")
            bad += 1
    if bad:
        gen = ref["signalGenerator"]
        sys.exit(f"{bad} signal(s) differ; the reference used numpy {gen['numpy']}, scipy {gen['scipy']}")
    print(f"{len(ref['signals'])} signals match")


def cmd_compare(args):
    ref = load(args.reference)["cases"]
    run = {c["name"]: c for c in load(args.run)["cases"]}
    problems = []
    compared = 0
    for name in sorted(ref):
        if name not in run:
            problems.append(f"{name}: missing from the run")
            continue
        case = run[name]
        if not case["repeatable"]:
            problems.append(f"{name}: not repeatable")
        caps = {str(c["tick"]): c for c in case["captures"]}
        for tick, expected in ref[name]["captures"].items():
            got = caps.get(tick)
            if got is None:
                problems.append(f"{name} tick {tick}: missing")
                continue
            for key in ("frequencyDomainSize", "timeDomainSize", "estimated", "estimatedDelta"):
                if got[key] != expected[key]:
                    problems.append(f"{name} tick {tick}: {key} {got[key]}, reference {expected[key]}")
            for array, digest in expected["sha256"].items():
                compared += 1
                a = got["arrays"].get(array)
                if a is None:
                    problems.append(f"{name} tick {tick}: {array} missing")
                elif a["sha256"] != digest:
                    problems.append(f"{name} tick {tick}: {array} differs"
                                    f" (sampled {a['values'][:4]}..., reference {expected['values'].get(array, [])[:4]}...)")
    for name in sorted(set(run) - set(ref)):
        problems.append(f"{name}: not in the reference")
    if problems:
        for p in problems[:60]:
            print(p)
        if len(problems) > 60:
            print(f"... and {len(problems) - 60} more")
        sys.exit(f"{len(problems)} difference(s) in {len(ref)} cases")
    print(f"bit-identical: {len(ref)} cases, {compared} arrays")


def read_arrays(run_path, dump_dir):
    out = {}
    for case in load(run_path)["cases"]:
        with open(os.path.join(dump_dir, case["name"] + ".f32"), "rb") as f:
            blob = f.read()
        for cap in case["captures"]:
            for name, a in cap["arrays"].items():
                n, off = a["n"], a["offset"]
                out[(case["name"], cap["tick"], name)] = struct.unpack_from(f"<{n}f", blob, off)
    return out


def cmd_diff(args):
    a = read_arrays(args.run_a, args.dump_a)
    b = read_arrays(args.run_b, args.dump_b)
    rows = 0
    for key in sorted(set(a) | set(b)):
        x, y = a.get(key), b.get(key)
        if x is None or y is None or len(x) != len(y):
            print(f"{key}: present or sized differently")
            rows += 1
            continue
        count, worst, where = 0, 0.0, -1
        for i, (u, v) in enumerate(zip(x, y)):
            if struct.pack("<f", u) != struct.pack("<f", v):
                count += 1
                d = abs(u - v) if math.isfinite(u) and math.isfinite(v) else math.inf
                if d > worst or where < 0:
                    worst, where = d, i
        if count:
            print(f"{key[0]} t{key[1]} {key[2]}: {count}/{len(x)} differ, max |d| {worst:.3g} at {where}")
            rows += 1
    if not rows:
        print("no differences")
    return 1 if rows else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("reduce")
    p.add_argument("run")
    p.add_argument("signals")
    p.add_argument("-o", "--output", required=True)
    p = sub.add_parser("check-signals")
    p.add_argument("reference")
    p.add_argument("signals")
    p = sub.add_parser("compare")
    p.add_argument("reference")
    p.add_argument("run")
    p = sub.add_parser("diff")
    p.add_argument("run_a")
    p.add_argument("dump_a")
    p.add_argument("run_b")
    p.add_argument("dump_b")
    args = ap.parse_args()
    return {"reduce": cmd_reduce, "check-signals": cmd_check_signals,
            "compare": cmd_compare, "diff": cmd_diff}[args.cmd](args) or 0


if __name__ == "__main__":
    sys.exit(main())
