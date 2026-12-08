"""Renders a Nitro engine port and the original C++ engine over a grid of settings and compares them.

usage: python3 -I compare_engine.py ENGINE_INDEX PREFIX [--file F] [--seconds 2] [--fast]
                                    [--trigger-every S] [--gate S] [--accent A] [--limit-db L]
  ENGINE_INDEX   as reference/build/plaits_render --list
  PREFIX         the port's function prefix (PREFIX_init / _reset / _render), in
                 nitro/engines/PREFIX.nitro.inc unless --file says otherwise

By default the Nitro IR runs without its fast-math flags, so a correct port matches the C++
bit for bit (every sample equal: compare_wav --exact). --fast keeps them, as Bitwig runs it (limit -40 dB: rounding
differences can drift a phase slowly, inaudibly). The grid is run untriggered, then, with
--trigger-every (or for engines that need it), triggered.
"""
from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
REF = ROOT / "reference/build/plaits_render"
OUT = HERE / "out"

# (note, harmonics, timbre, morph)
GRID = [
    (48, 0.5, 0.5, 0.5),
    (36, 0.0, 0.0, 0.0),
    (60, 0.25, 0.8, 0.3),
    (72, 0.9, 0.1, 0.9),
    (24, 0.6, 0.55, 0.45),
    (84, 0.3, 1.0, 1.0),
    (96, 0.75, 0.66, 0.2),
    (12, 1.0, 0.4, 0.7),
]


def run(cmd):
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.returncode not in (0, 1):
        sys.exit(f"{cmd[0]} failed:\n{r.stdout}{r.stderr}")
    return r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("engine", type=int)
    ap.add_argument("prefix")
    ap.add_argument("--file")
    ap.add_argument("--seconds", type=float, default=2.0)
    ap.add_argument("--fast", action="store_true")
    ap.add_argument("--trigger-every", type=float, default=0.0)
    ap.add_argument("--gate", type=float, default=0.01)
    ap.add_argument("--accent", type=float, default=0.8)
    ap.add_argument("--limit-db", type=float, default=None)
    ap.add_argument("--quiet", action="store_true", help="one line per setting")
    args = ap.parse_args()
    if args.limit_db is None:
        args.limit_db = -40.0 if args.fast else -120.0

    OUT.mkdir(exist_ok=True)
    expanded = HERE / "build" / f"engine_{args.prefix}.nitro"
    r = run([sys.executable, "-I", HERE / "build_nitro.py", HERE / "nitro/engine_test.nitro.in", expanded,
             "--tuning", "hardware", "--block", "12",
             "-D", f"ENGINE={args.prefix}", "-D", f"ENGINE_FILE={args.file or args.prefix + '.nitro.inc'}"])
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    r = run([sys.executable, "-I", ROOT / "tools/nitro_harness.py", "build", expanded] + ([] if args.fast else ["--exact"]))
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    binary = r.stdout.strip().splitlines()[-1]

    failures = 0
    for note, harmonics, timbre, morph in GRID:
        tag = f"e{args.engine}_n{note}_h{harmonics}_t{timbre}_m{morph}_tr{args.trigger_every}"
        ref_wav, test_wav = OUT / f"{tag}_ref.wav", OUT / f"{tag}_nitro.wav"
        common = ["--seconds", args.seconds]
        run([REF, "--engine", args.engine, "--block", 12, *common, "--note", note, "--harmonics", harmonics,
             "--timbre", timbre, "--morph", morph, "--accent", args.accent,
             "--trigger-every", args.trigger_every, "--gate", args.gate, ref_wav])
        run([binary, *common, "--set", f"note={note}", "--set", f"harmonics={harmonics}",
             "--set", f"timbre={timbre}", "--set", f"morph={morph}", "--set", f"accent={args.accent}",
             "--set", f"trigger_every={args.trigger_every}", "--set", f"gate={args.gate}", test_wav])
        r = run([sys.executable, "-I", ROOT / "tools/compare_wav.py", ref_wav, test_wav, "--limit-db", args.limit_db]
                + ([] if args.fast else ["--exact"]))
        status = "ok  " if r.returncode == 0 else "FAIL"
        failures += r.returncode
        detail = r.stdout.rstrip()
        if args.quiet:
            detail = " | ".join(line.split("ratio")[1].split("|")[0].strip() for line in detail.splitlines())
            print(f"{status} n{note:3} h{harmonics:<4} t{timbre:<4} m{morph:<4}  {detail}")
        else:
            print(f"{status} note {note:3} harmonics {harmonics:<4} timbre {timbre:<4} morph {morph:<4}")
            print(detail)
    print(f"engine {args.engine} ({args.prefix}): {len(GRID) - failures}/{len(GRID)} "
          + (f"within {args.limit_db} dB" if args.fast else "exact")
          + (f", triggered every {args.trigger_every}s" if args.trigger_every else ""))
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
