#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare a build's compiler warnings with cmake/warnings-baseline.txt.

docs/PLAN.md §1.4: inherited code may keep the warnings it had, per file;
new code may have none. This script reads the output of a full build (GCC,
Clang or MSVC) and counts, for every file of this repository, its distinct
warnings: one per (line, column, flag, text), so a warning in a header
counts once however many files include it, and edits that move lines do
not change the count. A file that is not in the baseline is allowed none.

    check_warnings.py --compiler gcc build.log            # check
    check_warnings.py --compiler gcc --write build.log    # rewrite that section
    check_warnings.py --compiler msvc --report build.log  # print counts only

Exit status 1 if any file has more warnings than its baseline. Files with
fewer are listed, so the baseline can be lowered in the same commit. A
compiler with no section yet is only reported.
"""

import argparse
import os
import re
import sys
from collections import defaultdict

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir))
BASELINE = os.path.join(ROOT, 'cmake', 'warnings-baseline.txt')
COMPILERS = ('gcc', 'clang', 'msvc')

# GCC and Clang: path:line:col: warning: text [-Wflag]
GNU = re.compile(r'^(?P<path>[^\s:][^:]*|[A-Za-z]:[^:]*):(?P<line>\d+):(?P<col>\d+): warning: '
                 r'(?P<text>.*?)(?: \[(?P<flag>-W[^\]]+)\])?\s*$')
# MSVC: path(line[,col]): warning C1234: text
MSVC = re.compile(r'^\s*(?P<path>[^()]+)\((?P<line>\d+)(?:,(?P<col>\d+))?\)\s*: warning (?P<flag>C\d+): '
                  r'(?P<text>.*)$')


def relative(path):
    """The path relative to the repository, or None for files outside it."""
    path = path.strip().replace('\\', '/')
    drive = re.match(r'^[A-Za-z]:/', path)
    if drive and os.name != 'nt':
        return None
    if not os.path.isabs(path) and not drive:
        path = os.path.join(ROOT, path)
    rel = os.path.relpath(os.path.normpath(path), ROOT).replace('\\', '/')
    if rel.startswith('../') or rel == '..':
        return None
    return rel


def count(log_lines, compiler):
    pattern = MSVC if compiler == 'msvc' else GNU
    found = defaultdict(set)
    outside = set()
    for line in log_lines:
        match = pattern.match(line.rstrip('\r\n'))
        if not match:
            continue
        rel = relative(match.group('path'))
        if rel is None:
            outside.add(match.group('path').strip())
            continue
        text = re.sub(r' \[[^\]]*\.vcxproj\]$', '', match.group('text').strip())
        found[rel].add((match.group('line'), match.group('col') or '', match.group('flag') or '', text))
    return {path: len(keys) for path, keys in found.items()}, outside


def read_baseline():
    sections = {}
    header = []
    current = None
    if not os.path.exists(BASELINE):
        return header, sections
    with open(BASELINE, encoding='utf-8') as file:
        for raw in file:
            line = raw.rstrip('\n')
            section = re.match(r'^\[(\w+)\]$', line)
            if section:
                current = section.group(1)
                sections.setdefault(current, {})
            elif not line.strip() or line.startswith('#'):
                if current is None:
                    header.append(line)
            else:
                number, path = line.split(None, 1)
                sections[current][path.strip()] = int(number)
    return header, sections


def write_baseline(header, sections):
    with open(BASELINE, 'w', encoding='utf-8', newline='\n') as file:
        for line in header:
            file.write(line + '\n')
        for name in COMPILERS:
            if name not in sections:
                continue
            file.write('\n[%s]\n' % name)
            for path in sorted(sections[name]):
                file.write('%d %s\n' % (sections[name][path], path))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--compiler', required=True, choices=COMPILERS)
    parser.add_argument('--write', action='store_true', help='rewrite this compiler\'s baseline section')
    parser.add_argument('--report', action='store_true', help='print the counts; do not compare')
    parser.add_argument('log', help='output of a full build')
    args = parser.parse_args()

    with open(args.log, encoding='utf-8', errors='replace') as file:
        counts, outside = count(file, args.compiler)
    total = sum(counts.values())

    if args.report or args.write:
        for path in sorted(counts):
            print('%d %s' % (counts[path], path))
        print('%d warnings in %d files of this repository' % (total, len(counts)))
        if outside:
            print('ignored: warnings in %d files outside it' % len(outside))
        if args.write:
            header, sections = read_baseline()
            sections[args.compiler] = counts
            write_baseline(header, sections)
            print('wrote [%s] in %s' % (args.compiler, os.path.relpath(BASELINE, ROOT)))
        return 0

    _, sections = read_baseline()
    if args.compiler not in sections:
        # No baseline recorded yet for this compiler (macOS and Windows
        # until their first CI run): report, do not fail.
        for path in sorted(counts):
            print('%d %s' % (counts[path], path))
        print('::warning::no [%s] section in cmake/warnings-baseline.txt yet; '
              'add the %d lines above to record it' % (args.compiler, len(counts)))
        return 0
    baseline = sections[args.compiler]
    worse = []
    better = []
    for path in sorted(set(counts) | set(baseline)):
        now, allowed = counts.get(path, 0), baseline.get(path, 0)
        if now > allowed:
            worse.append((path, now, allowed))
        elif now < allowed:
            better.append((path, now, allowed))
    for path, now, allowed in better:
        print('fewer warnings: %s %d (baseline %d); lower the baseline' % (path, now, allowed))
    for path, now, allowed in worse:
        kind = 'new file' if allowed == 0 else 'baseline %d' % allowed
        print('MORE WARNINGS: %s %d (%s)' % (path, now, kind))
    print('%s: %d warnings in %d files; %d files above the baseline'
          % (args.compiler, total, len(counts), len(worse)))
    return 1 if worse else 0


if __name__ == '__main__':
    sys.exit(main())
