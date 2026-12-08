"""Re-runs compare_engine.py for every ported engine (untriggered, then triggered for the
engines that use the trigger) and prints one line each.

usage: python3 -I check_all.py [--fast] [ENGINE_INDEX ...]
"""
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
# index: (prefix, uses the trigger)
PORTS = {
    0: ("vavcf", False), 1: ("pd", False), 2: ("sixop_a", True), 3: ("sixop_b", True), 4: ("sixop_c", True), 5: ("terrain", False), 6: ("strmach", False), 7: ("chiptune", True),
    8: ("va", False), 9: ("waveshaping", False), 10: ("fm", False), 11: ("grain", False),
    12: ("additive", False), 13: ("wavetable", False), 14: ("chord", False), 15: ("speech", True),
    16: ("swarm", True), 17: ("noise", True), 18: ("particle", True), 19: ("string", True),
    20: ("modal", True), 21: ("bd", True), 22: ("sd", True), 23: ("hh", True),
}


def main():
    extra = [a for a in sys.argv[1:] if a.startswith("--")]
    wanted = [int(a) for a in sys.argv[1:] if not a.startswith("--")] or sorted(PORTS)
    failed = 0
    for index in wanted:
        prefix, triggered = PORTS[index]
        if not (HERE / f"nitro/engines/{prefix}.nitro.inc").exists():
            print(f"engine {index} ({prefix}): not ported yet")
            continue
        for trig in ([0.0, 0.3] if triggered else [0.0]):
            r = subprocess.run([sys.executable, "-I", HERE / "compare_engine.py", str(index), prefix, "--quiet",
                                "--trigger-every", str(trig), *extra], capture_output=True, text=True)
            print(r.stdout.strip().splitlines()[-1] if r.stdout.strip() else r.stderr.strip())
            failed += r.returncode != 0
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
