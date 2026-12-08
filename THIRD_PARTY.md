# Third-party notices

## Mutable Instruments Plaits and stmlib (MIT)

The DSP of Macro 24 is a port to Nitro of the Plaits voice by Emilie Gillet (Mutable Instruments), from
<https://github.com/pichenettes/eurorack> (`plaits/`) and its `stmlib` library
(<https://github.com/pichenettes/stmlib>). The Nitro files in `source/plaits/nitro/` are derived from that code,
and so are the generated tables and data they include:

- `source/plaits/nitro/lib/lpc_words.nitro.inc`, from the speech engine's LPC word banks and phoneme data
  (`plaits/dsp/speech/`), made by `source/plaits/gen_lpc_words.py`;
- `source/plaits/nitro/lib/fm_algorithms.nitro.inc`, from the six-operator FM engine's algorithm tables
  (`plaits/dsp/fm/`), made by `source/plaits/gen_fm_algorithms.py`;
- the lookup tables inserted into the voice at build time (`plaits/resources.cc`, `stmlib/dsp/units.cc`), extracted by
  `source/tools/extract_tables.py`, and so the same tables inside the `.bwdevice` files;
- `source/reference/plaits_render.cc`, a small desktop test program that calls the original Plaits code
  (the original sources are not included: see the README).

The upstream files carry copyright notices from 2012 to 2021, all "Emilie Gillet"; the licence below applies to
every one of them.

```
Copyright 2012-2021 Emilie Gillet.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

Mutable Instruments' panel artwork and logo (CC BY-SA 3.0, not MIT) are not used: the panel art of Macro 24 is drawn
from scratch (`source/plaits/panel/`).

## Build-time tools (not included)

- [polarity/bitwig-devices-blueprint](https://github.com/polarity/bitwig-devices-blueprint): the Python modules that
  `source/plaits/build_device.py` imports to compile Nitro and write the device document. It is cloned separately, under
  its own licences (GPL-3.0 and MIT for parts of it).
- Bitwig Studio's own compiler classes, which `source/tools/nitro-ll/` calls at run time from your installed copy of
  Bitwig. Nothing of Bitwig is included here.
- The [Inter](https://rsms.me/inter/) font ("Inter Nerd Font Propo" is the patched build), SIL Open Font License,
  is used by `make_panel_art.py` for the panel legends. It is not included.
