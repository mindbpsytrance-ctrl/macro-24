"""Expands a Plaits Nitro template (*.nitro.in) into plain Nitro.

  @INCLUDE f@  the text of nitro/f (recursively), e.g. an engine's state and functions
  @TABLE_DECLS@  the lookup tables the expanded text uses, read from the upstream sources, as
               member arrays, plus `void init_tables()` that fills them: call it once, from the
               runtime-magic block (Bitwig does not guarantee member initializers for runtime
               arrays, a polyphonic voice especially)
  @A0@         NoteToFrequency's base, (440 / 8) / sample rate
  @SR@         kSampleRate: 48000 (hardware; what upstream's constants assume) or EC.samplerate
  @CSR@        kCorrectedSampleRate: 47872.34 (hardware) or EC.samplerate
  @BLOCK@      samples per rendered block (the module renders 12)

--tuning hardware   a0 = 55 / 47872.34, the module's real I2S rate: matches the C++
                    reference bit for bit in pitch (for the offline comparison)
--tuning host       a0 = 55 / EC.samplerate: in tune at the host's sample rate (the device)

usage: python3 -I build_nitro.py TEMPLATE.nitro.in OUT.nitro [--tuning hardware|host] [--block 12]
"""
from __future__ import annotations

import argparse
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "tools"))
import extract_tables  # noqa: E402

SOURCES = [
    ROOT / "upstream/eurorack/plaits/resources.cc",
    ROOT / "upstream/stmlib/dsp/units.cc",
]


def f32(x: float) -> float:
    return struct.unpack("f", struct.pack("f", x))[0]


def all_tables():
    found = {}
    for src in SOURCES:
        for name, ntype, values in extract_tables.tables(src.read_text()):
            found[name] = (ntype, values)
    return found


def expand_includes(text: str, base: Path, depth: int = 0, seen: set | None = None) -> str:
    """Each file is included once (the first time): engines share the lib/ blocks."""
    seen = set() if seen is None else seen
    if depth > 8:
        sys.exit("@INCLUDE nested too deep")
    def one(m):
        path = (base / m.group(1)).resolve()
        if path in seen:
            return f"// (already included: {path.name})"
        seen.add(path)
        return expand_includes(path.read_text(), path.parent, depth + 1, seen)
    return re.sub(r"@INCLUDE ([\w.\-/]+)@", one, text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("template", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--tuning", choices=["hardware", "host"], default="host")
    ap.add_argument("--block", type=int, default=12)
    ap.add_argument("-D", dest="defines", action="append", default=[], metavar="KEY=VALUE",
                    help="replace @KEY@ (before includes are expanded, and after)")
    args = ap.parse_args()
    defines = dict(d.split("=", 1) for d in args.defines)

    def define(t):
        for key, val in defines.items():
            t = t.replace(f"@{key}@", val)
        return t

    text = define(expand_includes(define(args.template.read_text()), args.template.parent))
    code = re.sub(r"//[^\n]*", "", text.replace("@TABLE_DECLS@", ""))
    tables = all_tables()
    used = [name for name in tables if re.search(rf"\b{name}\b", code)]
    decls, fills = [], []
    for name in used:
        ntype, values = tables[name]
        body = ", ".join(extract_tables.nitro_value(v, ntype) for v in values)
        # Not `const`: Nitro lowers a const array indexed at run time to an `extractvalue` with
        # a variable index, which is invalid LLVM. A member array indexed from memory works.
        decls.append(f"    {ntype}[{len(values)}] {name};")
        fills.append(f"        {name} = [{body}];")
    decls.append("    void init_tables()\n    {\n" + "\n".join(fills) + "\n    }")
    text = text.replace("@TABLE_DECLS@", "\n".join(decls))

    if args.tuning == "hardware":
        a0 = "%.9g" % f32(f32(55.0) / f32(47872.34))
        comment = "Hardware tuning: the module's I2S rate, 47872.34 Hz."
        sr = "48000.0"
        csr = "47872.34"
    else:
        a0 = "55.0 / EC.samplerate"
        comment = "Host tuning: the host's sample rate."
        sr = "EC.samplerate"
        csr = "EC.samplerate"

    text = (text.replace("@A0@", a0)
                .replace("@A0_COMMENT@", comment)
                .replace("@SR@", sr)
                .replace("@CSR@", csr)
                .replace("@BLOCK@", str(args.block)))
    leftover = re.findall(r"@[A-Z0-9_]+@", text)
    if leftover:
        sys.exit(f"unexpanded placeholders: {leftover}")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(text)
    print(f"{args.out}: tables {', '.join(used) or '-'}; a0 = {a0}; block {args.block}")


if __name__ == "__main__":
    main()
