# Macro 24

A polyphonic synth for Bitwig Studio that puts the 24 synthesis models of the Mutable Instruments Plaits voice in a native Nitro device. It comes in two panel looks: **Macro 24** (light grey) and **Macro 24 Mist** (pale grey-blue). Both have the same sound, parameters and presets.

The DSP is a port of Emilie Gillet's MIT-licensed code (see [THIRD_PARTY.md](THIRD_PARTY.md)), checked against the original C++ sample by sample.

![Macro 24 panel](source/plaits/panel/preview.png)

*Français plus bas.*

## Features

- **24 models**: VA filter, phase distortion, three six-operator FM banks, wave terrain, string machine, chiptune, virtual analog, waveshaper, two-operator FM, formant/grain, additive, wavetable, chords, speech, swarm, filtered noise, particles, string, modal, bass drum, snare drum and hi-hat. Each has its HARMONICS, TIMBRE and MORPH controls and its OUT and AUX outputs (mixed with the **Out / Aux** knob).
- **The whole voice**: the decay envelope drives the low-pass gate and three amounts (Envelope > Frequency, Timbre and Morph), with the DECAY and COLOUR knobs. A note is a trigger, as on the module with only TRIGGER patched.
- **Sustain** (on by default): a held note keeps the low-pass gate open and it closes with DECAY after release. Off, each note pings the gate. The physical and drum models keep their own decay either way.
- **Polyphonic**, with pitch from the note and pitch bend, **Tune** (±24 semitones), **Velocity** (accent and level), **Level** and a **Release** fade after note off (5 ms to 10 s; some models never decay on their own).
- **Legato** and **Glide**: with LEGATO on the device plays one voice, a note played over a held one changes its pitch without a new trigger, and releasing it goes back to the key still held. GLIDE sets the slide time (1 ms to 2 s).
- **Model changes without clicks**: the playing model fades out over 4 ms, the voice switches in the silence and the new model fades in. A fixed trim per model evens out the levels between models.
- All 24 models and the voice match the original C++ exactly when checked offline (`source/plaits/check_all.py`, `compare_voice.py`), without Nitro's fast-math flags. In Bitwig, Nitro runs with fast-math, so rounding can drift a phase slowly on some chaotic patches (hard sync, full FM feedback), at -30 to -50 dB after seconds.
- Panel drawn for this device: a 3D-rendered look with a model matrix, one icon and LED per model, and a tooltip with each model's name.

## Requirements

- Bitwig Studio **6.1.7**. Built and tested on Linux with 6.1.7 only.
- **Patchbay Mod Loader** with **Framework: Nitro Devices** (called **Custom Nitro Registration** in older releases). Bitwig does not load custom Nitro devices on its own.

## Install

1. Download a [Patchbay Mod Loader release](https://github.com/shaboogen-dev/Patchbay/releases) that supports your Bitwig version and follow `INSTALL.md` in the ZIP.
2. Download this repository and keep the `Bitwig-6.1.7` folder somewhere permanent.
3. Close Bitwig. In Patchbay, enable **Framework: Nitro Devices**, open **Tools → Device Folders** and select the `Bitwig-6.1.7` folder. Click **Load** to start Bitwig.
4. Macro 24 and Macro 24 Mist appear in the device browser. To get the presets, copy the files of the `Presets` folder into `Bitwig Studio/Library/Presets/Macro 24`.

The two devices have different IDs, so you can register both. Register only one copy of each.

## Updating

Close Bitwig, replace the `.bwdevice` files in the `Bitwig-6.1.7` folder and copy the new presets. In projects that already use the device, delete it and insert it again: Bitwig keeps the panel drawings a device was created with.

## Presets

Five sounds by MindB (`[MindB] Grain SnH 01`, `Rainy Sin 01`, `Rainy SnH 01`, `02` and `05`), saved for Macro 24.

## Build from source

The sources are in [`source/`](source): the panel and device graph (`plaits/build_device.py`, `plaits/panel/`), the Nitro DSP (`plaits/nitro/`), and the tools to check the port against the original C++ (`tools/`, `reference/`).

1. Set up [polarity/bitwig-devices-blueprint](https://github.com/polarity/bitwig-devices-blueprint) as its [BUILD guide](https://github.com/polarity/bitwig-devices-blueprint/blob/main/docs/BUILD.md) says (its Python environment, the Nitro bridge, which uses the compiler from your own Bitwig installation, and the document codec). Clone it as `source/bitwig-devices-blueprint`, or set `BLUEPRINT` to where it is.
2. Clone the upstream sources the port reads its tables and checks against (they are not copied here):

   ```bash
   cd source
   mkdir upstream && cd upstream
   git clone https://github.com/pichenettes/eurorack
   git clone https://github.com/pichenettes/stmlib
   rm -r eurorack/stmlib && ln -s ../stmlib eurorack/stmlib   # eurorack's stmlib is a submodule
   cd ..
   ```

3. Build the devices:

   ```bash
   python3 -I plaits/build_device.py --device plaits --out build/"Macro 24.bwdevice"
   python3 -I plaits/build_device.py --device plaits --skin mist --out build/"Macro 24 Mist.bwdevice"
   ```

   Run it with the blueprint's Python (`<blueprint>/.venv/bin/python`), which also needs `Pillow` (and `pycairo` for `--regen-art`). The legends use the [Inter](https://rsms.me/inter/) font (SIL Open Font License, not included; "Inter Nerd Font Propo" is the name the script asks for).

   The finished panel art is included (`plaits/panel/out`, `out_mist`), so this gives the same files, byte for byte, as the ones in `Bitwig-6.1.7`. To redraw the panel, add `--regen-art`: it needs `pycairo`, and the 3D look needs Blender renders, which are not included (about 40 MB of PNG): `cd plaits/panel && python3 -I make_panel_art.py --print && blender -b -P render_panel.py` (add `MACRO24_SKIN=mist` for Mist). Without the renders, `--regen-art` draws a flat panel with the same layout.

4. Check the port against the original (optional):

   ```bash
   sh reference/build.sh                                  # builds the original Plaits for the desktop (g++)
   python3 -I plaits/check_all.py                         # every model: bit-exact or not
   python3 -I plaits/compare_voice.py --quiet                # the whole voice (16-bit output)
   ```

   `tools/nitro_harness.py` and `tools/nitro-ll/` run Bitwig's own Nitro front end from your installed Bitwig (`BITWIG=/opt/bitwig-studio` by default, needs `javac` and `clang`). The wrapper `NitroLL.java` calls into your copy of `bitwig.jar` at run time; no Bitwig code is in this repository.

Contributions are welcome: open an issue or a pull request.

## Credits and license

Copyright (C) 2026 MindB.

Macro 24 (the devices, the Nitro port, its tools, the panel art and the presets) is free software: you can redistribute it and/or modify it under the terms of the [GNU General Public License version 3](LICENSE) (GPL-3.0) as published by the Free Software Foundation. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

The DSP is a port of Emilie Gillet's MIT-licensed code (Mutable Instruments Plaits and stmlib). Her copyright and the MIT licence are in [THIRD_PARTY.md](THIRD_PARTY.md).

Plaits and Mutable Instruments are trademarks of Mutable Instruments (Emilie Gillet). Bitwig and Bitwig Studio are trademarks of Bitwig GmbH. This project is not affiliated with or endorsed by either of them. The panel art is original and uses none of Mutable Instruments' artwork.

---

## Français

Macro 24 est un synthé polyphonique pour Bitwig Studio qui met les 24 modèles de synthèse de la voix Plaits (Mutable Instruments) dans un device Nitro natif. Il existe en deux looks : **Macro 24** (gris clair) et **Macro 24 Mist** (gris-bleu pâle), avec le même son, les mêmes paramètres et les mêmes presets.

Le DSP est un portage du code de Emilie Gillet, sous licence MIT (voir [THIRD_PARTY.md](THIRD_PARTY.md)), vérifié échantillon par échantillon contre le C++ d'origine.

**Contenu :** les 24 modèles (VA, distorsion de phase, FM six opérateurs, terrain d'ondes, string machine, chiptune, waveshaper, FM, formants/grains, additif, wavetable, accords, voix, essaim, bruit filtré, particules, corde, modal, grosse caisse, caisse claire, charleston), la voix complète (enveloppe de decay, low-pass gate, modulations Enveloppe > Fréquence / Timbre / Morph), Sustain, Legato et Glide, vélocité, release, pitch bend.

**Prérequis :** Bitwig Studio 6.1.7 et Patchbay Mod Loader avec **Framework: Nitro Devices** (anciennement Custom Nitro Registration). Testé seulement sous Linux avec Bitwig 6.1.7.

**Installation :**
1. Installe Patchbay en suivant les étapes ci-dessus.
2. Dans **Tools → Device Folders**, sélectionne le dossier `Bitwig-6.1.7`, puis lance Bitwig avec **Load**.
3. Copie les presets dans `Bitwig Studio/Library/Presets/Macro 24`.

**Mise à jour :** remplace les fichiers `.bwdevice` et les presets, puis, dans les projets existants, supprime le device et réinsère-le.

**Sources :** dans le dossier `source/`. Pour compiler, voir « Build from source » plus haut : il faut le dépôt polarity/bitwig-devices-blueprint et les dépôts `pichenettes/eurorack` et `pichenettes/stmlib` (non inclus ; le build y lit les tables de Plaits). L'habillage final du panneau est inclus : le build redonne les mêmes fichiers, octet pour octet, que ceux de `Bitwig-6.1.7`. Pour redessiner le panneau, ajoute `--regen-art` (pycairo ; les rendus 3D Blender ne sont pas inclus). Les contributions sont les bienvenues.

**Licence :** GNU GPL version 3 (GPL-3.0) pour le code et les créations de MindB ; le DSP est un portage du code MIT de Emilie Gillet, dont la notice est dans THIRD_PARTY.md. Plaits et Mutable Instruments sont des marques de Mutable Instruments ; ce projet n'est ni affilié à elles ni approuvé par elles.
