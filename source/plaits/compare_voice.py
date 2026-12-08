"""Renders the Nitro Plaits voice (nitro/voice_test.nitro.in) and the original C++ voice
(plaits_render --mode voice) for engines over a grid of settings, and compares them.

usage: python3 -I compare_voice.py [ENGINES...] [--seconds 2] [--fast] [--trigger-every S]
                                   [--decay D] [--lpg L] [--quiet]
  ENGINES   engine indices (default: all 24)
The output is the module's 16-bit samples, so an exact port is bit-exact here too.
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
GRID = [(48, 0.5, 0.5, 0.5), (60, 0.25, 0.8, 0.3), (36, 0.9, 0.1, 0.9), (72, 0.6, 0.55, 0.45)]


def run(cmd):
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.returncode not in (0, 1):
        sys.exit(f"{cmd[0]} failed:\n{r.stdout}{r.stderr}")
    return r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("engines", type=int, nargs="*")
    ap.add_argument("--seconds", type=float, default=2.0)
    ap.add_argument("--fast", action="store_true")
    ap.add_argument("--trigger-every", type=float, default=0.0)
    ap.add_argument("--gate", type=float, default=0.01)
    ap.add_argument("--decay", type=float, default=0.5)
    ap.add_argument("--lpg", type=float, default=0.5)
    ap.add_argument("--limit-db", type=float, default=None)
    ap.add_argument("--quiet", action="store_true")
    ap.add_argument("--level-gate", action="store_true", help="LEVEL patched with the gate too (Macro 24's Sustain)")
    args = ap.parse_args()
    engines = args.engines or list(range(24))
    if args.limit_db is None:
        args.limit_db = -40.0 if args.fast else -120.0

    OUT.mkdir(exist_ok=True)
    expanded = HERE / "build" / "voice_test.nitro"
    r = run([sys.executable, "-I", HERE / "build_nitro.py", HERE / "nitro/voice_test.nitro.in", expanded,
             "--tuning", "hardware", "--block", "12"])
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    r = run([sys.executable, "-I", ROOT / "tools/nitro_harness.py", "build", expanded] + ([] if args.fast else ["--exact"]))
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    binary = r.stdout.strip().splitlines()[-1]

    total_fail = 0
    for engine in engines:
        failures = 0
        for note, harmonics, timbre, morph in GRID:
            tag = f"v{engine}_n{note}_h{harmonics}_t{timbre}_m{morph}_tr{args.trigger_every}_d{args.decay}_l{args.lpg}_lg{int(args.level_gate)}"
            ref_wav, test_wav = OUT / f"{tag}_ref.wav", OUT / f"{tag}_nitro.wav"
            settings = {"note": note, "harmonics": harmonics, "timbre": timbre, "morph": morph,
                        "trigger_every": args.trigger_every, "gate": args.gate, "decay": args.decay, "lpg": args.lpg}
            run([REF, "--mode", "voice", "--engine", engine, "--block", 12, "--seconds", args.seconds]
                + sum([[f"--{k.replace('_', '-')}", v] for k, v in settings.items()], [])
                + (["--level-gate"] if args.level_gate else []) + [ref_wav])
            sets = sum([["--set", f"{k}={v}"] for k, v in {**settings, "engine": engine,
                                                             "level_gate": int(args.level_gate)}.items()], [])
            run([binary, "--seconds", args.seconds, *sets, test_wav])
            r = run([sys.executable, "-I", ROOT / "tools/compare_wav.py", ref_wav, test_wav, "--limit-db", args.limit_db]
                + ([] if args.fast else ["--exact"]))
            failures += r.returncode
            if not args.quiet:
                status = "ok  " if r.returncode == 0 else "FAIL"
                detail = " | ".join(line.split("ratio")[1].split("|")[0].strip() for line in r.stdout.splitlines())
                print(f"  {status} e{engine:2} n{note:3} h{harmonics:<4} t{timbre:<4} m{morph:<4}  {detail}")
        print(f"voice, engine {engine:2}: {len(GRID) - failures}/{len(GRID)} "
              + (f"within {args.limit_db} dB" if args.fast else "exact")
              + (f", triggered every {args.trigger_every}s" if args.trigger_every else ""))
        total_fail += failures
    sys.exit(1 if total_fail else 0)


if __name__ == "__main__":
    main()
