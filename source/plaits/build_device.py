"""Builds the playable devices, polyphonic Bitwig instruments (.bwdevice, Bitwig 6.1.7 Linux)
loaded through Patchbay like KickForge:
  --device va      Macro VA: Plaits' virtual analog engine alone (nitro/voice_va.nitro.in)
  --device plaits  Macro 24: the whole Plaits voice, 24 models (nitro/voice_plaits.nitro.in)

Graph (as Polarity's FILAR, a polyphonic Nitro instrument):
  note proxy -> note input (class 1435) -> voice manager (class 350, polyphonic)
  -> voice core (Nitro, polyphonic; note_in from the manager's outport 8)
  -> voice mixer (class 313, polyphonic: out_lr + voice_active) -> x1 -> audio out
Parameters are plain decimal atoms, shared by every voice.

usage: python3 -I build_device.py [--device va|plaits] [--out PATH] [--json PATH]
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
# polarity/bitwig-devices-blueprint, cloned next to plaits/ (or point BLUEPRINT at your clone)
BLUEPRINT = Path(os.environ.get("BLUEPRINT", HERE.parent / "bitwig-devices-blueprint"))
sys.path[:0] = [str(BLUEPRINT), str(BLUEPRINT / "scripts"), str(BLUEPRINT / "tools/nitro_ast/src")]

import compiler_profiles  # noqa: E402
from devices.common.document_graph import iter_owned_objects  # noqa: E402
from devices.common.panel_helpers import connection, grid_layout, obj, value as v  # noqa: E402

INPUTS = BLUEPRINT / "local/host-tools/linux-x86_64-bitwig-6.1.7/compiler-inputs.json"
CODEC = BLUEPRINT / "tools/document_codec/target/release/bwmodule-parser"

# Working name: Mutable's module names are theirs, the final name comes later.
UUID = "3f7c2a91-5d4e-4b8a-9c61-0e2f8d7b4a15"
NAME = "Macro VA"
CREATOR = "Macro"
DESCRIPTION = "Polyphonic macro oscillator: Plaits' virtual analog engine (Mutable Instruments, MIT)"
KEYWORDS = "plaits mutable macro oscillator virtual analog synth"
VERSION = "6.1.7"
REVISION_TAG = "v2-va-bend"

# Bitwig's serialized units and domains (as KickForge's build).
U_NONE, U_PCT, U_DB, U_S, U_HZ, U_ST, U_BEATS, U_CENTS, U_ST_REL, U_DEG, U_MS = 0, 1, 2, 3, 4, 5, 8, 9, 10, 15, 18
D_LIN, D_DB, D_PITCH, D_PITCH_REL, D_LOG = 0, 1, 2, 6, 7

# (preset id, Nitro port, label, short, min, max, default, unit, decimals, origin, domain);
# the voice core's audio inputs after note_in, in this order.
PARAMS = [
    ("HARMONICS", "harmonics", "Harmonics", "Harm", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
    ("TIMBRE", "timbre", "Timbre", "Timbre", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
    ("MORPH", "morph", "Morph", "Morph", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
    ("TUNE", "tune", "Tune", "Tune", -24.0, 24.0, 0.0, U_ST_REL, 2, 0, D_PITCH_REL),
    ("AUX_MIX", "aux_mix", "Out / Aux", "Aux", 0.0, 1.0, 0.0, U_PCT, 0, 0, D_LIN),
    ("ATTACK", "attack", "Attack", "Att", 0.001, 2.0, 0.002, U_MS, 1, 0, D_LOG),
    ("RELEASE", "release", "Release", "Rel", 0.005, 5.0, 0.3, U_MS, 0, 0, D_LOG),
    ("VELOCITY", "velocity", "Velocity", "Vel", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
    ("LEVEL", "level", "Level", "Level", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
]

# Panel: two rows of knobs (grid units; Bitwig's standard device height is 53).
KNOB_W, KNOB_H = 12, 12
ROWS = [["HARMONICS", "TIMBRE", "MORPH", "AUX_MIX"], ["TUNE", "ATTACK", "RELEASE", "VELOCITY", "LEVEL"]]
TIPS = {
    "HARMONICS": "Detuning of the second oscillator (Plaits HARMONICS)",
    "TIMBRE": "Square width and hard sync (Plaits TIMBRE)",
    "MORPH": "Saw shape (Plaits MORPH)",
    "AUX_MIX": "OUT (square + saw) to AUX (dual sync waveshape)",
    "TUNE": "Transposition in semitones",
    "ATTACK": "Note attack",
    "RELEASE": "Note release",
    "VELOCITY": "How much velocity sets the level",
    "LEVEL": "Output level of each voice",
}
PANEL_W, PANEL_H = 4 + KNOB_W * 5 + 2, 53
FOOTER = "virtual analog  ·  Plaits engine, Mutable Instruments (MIT)"
VOICE = "voice_va"
SWITCHES = []       # (preset id, Nitro port, label, items, default, tooltip): indexed atoms, i32 value ports
PANEL_ART = False   # Macro 24: the drawn panel (panel/layout.py, panel/make_panel_art.py)
# Macro 24: a second, monophonic copy of the voice (the legato voice) on the note input, which
# plays while LEGATO is on (the polyphonic voices then let the notes pass) and adds the
# polyphonic voices' sum to its own output. Bitwig's voice settings (mono, legato glide) are
# static attributes of the voice manager, which a panel cannot switch, hence the second voice.
LEGATO_VOICE = False

MODELS = ("VA filter", "phase distortion", "6-op FM A", "6-op FM B", "6-op FM C", "wave terrain",
          "string machine", "chiptune", "virtual analog", "waveshaper", "2-op FM", "formant/grain",
          "additive", "wavetable", "chords", "speech", "swarm", "filtered noise", "particles",
          "string", "modal", "bass drum", "snare drum", "hi-hat")

# The full device: the whole Plaits voice. Working name, our own (Mutable's are theirs).
PLAITS = {
    "UUID": "3f59c874-0dbd-4a32-b257-231c4bb44a0b",
    "NAME": "Macro 24",
    "DESCRIPTION": "Polyphonic macro oscillator, 24 models: the Plaits voice (Mutable Instruments, MIT)",
    "KEYWORDS": "plaits mutable macro oscillator fm speech drums string modal chords synth",
    "REVISION_TAG": "v13-plaits-glide",
    "PARAMS": [
        ("MODEL", "model", "Model", "Model", 0.0, 23.0, 8.0, U_NONE, 0, 0, D_LIN),
        ("HARMONICS", "harmonics", "Harmonics", "Harm", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
        ("TIMBRE", "timbre", "Timbre", "Timbre", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
        ("MORPH", "morph", "Morph", "Morph", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
        ("TUNE", "tune", "Tune", "Tune", -24.0, 24.0, 0.0, U_ST_REL, 2, 0, D_PITCH_REL),
        ("FM_AMOUNT", "fm_amount", "Envelope > Frequency", "Env>Frq", -1.0, 1.0, 0.0, U_PCT, 0, 0, D_LIN),
        ("TIMBRE_AMOUNT", "timbre_amount", "Envelope > Timbre", "Env>Tmb", -1.0, 1.0, 0.0, U_PCT, 0, 0, D_LIN),
        ("MORPH_AMOUNT", "morph_amount", "Envelope > Morph", "Env>Mrp", -1.0, 1.0, 0.0, U_PCT, 0, 0, D_LIN),
        ("DECAY", "decay", "Decay", "Decay", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
        ("LPG_COLOUR", "lpg_colour", "LPG Colour", "Colour", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
        ("AUX_MIX", "aux_mix", "Out / Aux", "Aux", 0.0, 1.0, 0.0, U_PCT, 0, 0, D_LIN),
        ("VELOCITY", "velocity", "Velocity", "Vel", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
        ("LEVEL", "level", "Level", "Level", 0.0, 1.0, 0.5, U_PCT, 0, 0, D_LIN),
        ("RELEASE", "release", "Release", "Rel", 0.005, 10.0, 2.0, U_MS, 0, 0, D_LOG),
        ("GLIDE", "glide", "Glide", "Glide", 0.001, 2.0, 0.08, U_MS, 0, 0, D_LOG),
    ],
    "ROWS": [["MODEL", "HARMONICS", "TIMBRE", "MORPH", "TUNE", "AUX_MIX", "LEVEL"],
             ["FM_AMOUNT", "TIMBRE_AMOUNT", "MORPH_AMOUNT", "DECAY", "LPG_COLOUR", "VELOCITY", "RELEASE"]],
    "TIPS": {
        "MODEL": "Synthesis model: " + ", ".join(f"{i} {m}" for i, m in enumerate(MODELS)),
        "HARMONICS": "Plaits HARMONICS: the model's first parameter",
        "TIMBRE": "Plaits TIMBRE",
        "MORPH": "Plaits MORPH",
        "TUNE": "Transposition in semitones",
        "FM_AMOUNT": "How much the decay envelope bends the pitch (Plaits FM attenuverter)",
        "TIMBRE_AMOUNT": "How much the decay envelope moves TIMBRE (chiptune: envelope shape)",
        "MORPH_AMOUNT": "How much the decay envelope moves MORPH",
        "DECAY": "Decay of the envelope and of the low-pass gate",
        "LPG_COLOUR": "Low-pass gate response, from VCA to VCF",
        "AUX_MIX": "OUT to AUX (each model's second output)",
        "VELOCITY": "How much velocity sets accent and level",
        "LEVEL": "Output level of each voice",
        "RELEASE": "Fade after note off (the models' own decay goes on underneath)",
        "GLIDE": "Legato: the time a note played over a held one takes to slide to its pitch "
                 "(1 ms: no slide)",
    },
    "PANEL_W": 4 + KNOB_W * 7 + 2,
    "FOOTER": "24 models  ·  Plaits voice, Mutable Instruments (MIT)",
    "VOICE": "voice_plaits",
    "PANEL_ART": True,
    "SWITCHES": [("SUSTAIN", "sustain", "Sustain", ["Off", "On"], 1,
                  "Sustain: on, a held note keeps the low-pass gate open (it closes with DECAY "
                  "once released); off, each note pings it, as the module. The physical and drum "
                  "models keep their own decay"),
                 ("LEGATO", "legato", "Legato", ["Off", "On"], 0,
                  "Legato: on, one voice; a note played over a held one changes its pitch "
                  "without a new trigger (the envelope and low-pass gate carry on), releasing it "
                  "goes back to the key still held. Off, polyphonic")],
    "LEGATO_VOICE": True,
}

# Macro 24 in a paler look (panel/layout.py SKIN "mist"): the same voice, parameters and knobs,
# its own device so the two can sit side by side.
PLAITS_SKINS = {
    "mist": {
        "UUID": "5938bb8c-7d67-4f60-a6b1-256ebe04b005",
        "NAME": "Macro 24 Mist",
        "REVISION_TAG": "v4-mist",
    },
}

NOTE_EVENT = "{i32, i32, i32, float, i32, i32, i32, [ 16 x i8 ]}"


def owned(*objects):
    return [{"Object": item} for item in objects]


def settings(connections=(), poly=False):
    desktop = obj(17, "desktop_settings", {
        "x#17": v("Int16", 0), "y#18": v("Int16", 0), "color#19": v("Color", [0.5, 0.5, 0.5, 1.0]),
    })
    return v("Object", obj(236, "component_settings", {
        "desktop_settings#612": v("Object", desktop),
        "inport_connections#614": v("ObjectList", list(connections)),
        "is_polyphonic#615": v("Bool", poly),
    }))


def proxy_in(*, note):
    fields = {
        "name#498": v("String", ""), "description#4741": v("String", ""),
        "decorated_name#499": v("String", " Note out" if note else " Audio out (PARENT)"),
        "is_inport#500": v("Bool", False), "is_optional#1384": v("Bool", False),
        "exclude_from_graph#7174": v("Bool", False),
    }
    if note:
        fields["oversampling#13326"] = v("Byte", 0)
        port = obj(61, "note_port", fields)
    else:
        fields.update({"channel_count#372": v("Byte", 3), "oversampling#13324": v("Byte", 0)})
        port = obj(242, "audio_port", fields)
    return obj(154, "proxy_in_port_component", {"settings#6194": settings(), "port#301": v("Object", port)})


def proxy_out(connections):
    port = obj(242, "audio_port", {
        "name#498": v("String", ""), "description#4741": v("String", ""),
        "decorated_name#499": v("String", " Audio in (PARENT)"), "is_inport#500": v("Bool", True),
        "is_optional#1384": v("Bool", False), "exclude_from_graph#7174": v("Bool", False),
        "channel_count#372": v("Byte", 3), "oversampling#13324": v("Byte", 0),
    })
    return obj(50, "proxy_out_port_component", {"settings#6194": settings(connections), "port#301": v("Object", port)})


def decimal_atom(pid, label, short, lo, hi, default, unit, decimals, origin, domain=D_LIN):
    value_type = obj(123, "decimal_value_type", {
        "min#292": v("Double", lo), "max#293": v("Double", hi),
        "default_value#891": v("Double", default), "domain#294": v("Byte", domain),
        "engine_domain#295": v("Byte", domain if domain in (D_LIN, D_PITCH_REL) else D_LIN),
        "value_origin#3014": v("Byte", origin),
        "pixel_step_size#1988": v("Double", -1.0), "unit#296": v("Byte", unit),
        "parameter_smoothing#4433": v("Bool", True), "allow_automation_curves#4434": v("Bool", True),
        "#297": v("Byte", decimals),
    })
    return obj(289, "decimal_value_atom", {
        "settings#6194": settings(), "channel_count#607": v("Byte", 0), "oversampling#608": v("Byte", 0),
        "name#374": v("String", label), "short_name#821": v("String", short),
        "preset_identifier#701": v("String", pid), "modulations_to_ignore#3826": v("String", ""),
        "value_type#702": v("Object", value_type), "value#712": v("Double", default),
        "allow_automation#7489": v("Bool", True), "allow_modulation#7490": v("Bool", True),
    })


def indexed_atom(pid, label, items, default):
    entries = [obj(258, "indexed_value_item", {
        "id#650": v("Byte", i), "name#651": v("String", name), "icon#9823": v("String", ""),
        "description#9824": v("String", ""), "deprecated#10795": v("Bool", False),
    }) for i, name in enumerate(items)]
    value_type = obj(155, "indexed_value_type", {
        "items#393": v("ObjectList", owned(*entries)), "default_value#6958": v("Byte", default),
        "is_periodic#16667": v("Bool", False),
    })
    return obj(180, "indexed_value_atom", {
        "settings#6194": settings(), "channel_count#607": v("Byte", 0), "oversampling#608": v("Byte", 0),
        "preset_identifier#701": v("String", pid), "name#374": v("String", label),
        "short_name#821": v("String", label), "should_inherit_name#10561": v("Bool", False),
        "modulations_to_ignore#3826": v("String", ""), "value_type#702": v("Object", value_type),
        "allow_automation#7489": v("Bool", True), "allow_modulation#7490": v("Bool", True),
        "value#457": v("Byte", default),
    })


def toggle_group(binding, tooltip, x, y, w, h):
    return obj(1712, "button_group_chooser_panel_item", {
        "layout_settings#6226": layout(x, y, w, h), "is_visible#6309": v("Bool", True),
        "is_enabled#6310": v("Bool", True), "tooltip_text#6867": v("String", tooltip),
        "help_id#10543": v("String", ""), "help_location#10546": v("Byte", 0),
        "data_model#6220": binding, "attribute_id#11012": v("Int16", 457),
        "is_horizontal#6255": v("Bool", True), "break_count#6256": v("Byte", 0),
        "label_style#6257": v("Byte", 0), "button_style#7548": v("Byte", 0), "color#10143": v("Int16", 0),
    })


def nitro_port(name, index, channels, kind, *, output=False, event=""):
    return obj(2428, "nitro_port_info", {
        "name#8557": v("String", name), "desc#8558": v("String", ""),
        "channel_count#8559": v("Byte", channels), "index#8560": v("Byte", index),
        "kind#8561": v("Byte", kind), "is_input#8562": v("Bool", not output),
        "is_double_precision#10071": v("Bool", False), "is_compressed_mask#8563": v("Int32", 16777215),
        "is_compressable#8564": v("Bool", False), "event_size#8565": v("Byte", 44 if event else 0),
        "event_type#8566": v("String", event),
    })


def layout(x, y, w, h):
    return v("Object", grid_layout(x, y, w, h))


def label(text, x, y, w, h=3, align=1):
    return obj(1683, "label_panel_item", {
        "layout_settings#6226": layout(x, y, w, h), "text#6219": v("String", text),
        "color#6520": v("Int16", 6), "horizontal_alignment#6400": v("Byte", align),
        "vertical_alignment#6401": v("Byte", 1), "is_visible#6309": v("Bool", True),
    })


def knob(binding, title, tooltip, x, y, w=KNOB_W, h=KNOB_H):
    return obj(1687, "knob_panel_item", {
        "layout_settings#6226": layout(x, y, w, h), "is_visible#6309": v("Bool", True),
        "is_enabled#6310": v("Bool", True), "tooltip_text#6867": v("String", tooltip),
        "data_model#6220": binding, "title#6241": v("String", title), "knob_size#6223": v("Byte", 1),
        "show_value_popup#10569": v("Bool", True), "attribute_id#11012": v("Int16", 712),
        "knob_style#7055": v("Byte", 3), "label_color#7056": v("Int16", 6), "pie_color#7057": v("Byte", 0),
        "help_id#10543": v("String", ""),
    })


def grid(items):
    return obj(1681, "grid_panel_item", {
        "layout_settings#6226": v("NullObject"), "items#6221": v("ObjectList", owned(*items)),
        "border_style#6228": v("Byte", 0), "title#6242": v("String", ""),
        "show_title#6243": v("Bool", False), "title_color#6522": v("Byte", 6), "brightness#6245": v("Byte", 0),
    })


def panel(name, items, width, height, expressions=()):
    return obj(1680, "panel", {
        "name#6211": v("String", name), "root_item#6212": v("Object", grid(items)),
        "width#6232": v("Int16", width), "height#6233": v("Byte", height),
        "expressions#6277": v("ObjectList", owned(*expressions)),
    })


# ---- Macro 24's drawn panel (panel/): the native knobs first, then the opaque panel image over
# them (images take no clicks: the knobs under it still do), then the pointers, LEDs and model
# names, each image shown by a panel expression on its parameter's value.
ART = HERE / "panel"
sys.path.insert(0, str(ART))


ART_OUT = "out"      # the skin's art folder (panel/layout.py OUT_DIR), set by --skin


def art_cells():
    return json.loads((ART / ART_OUT / "cells.json").read_text())


def image(name, cell, tooltip=None):
    svg = (ART / ART_OUT / f"{name}.svg").read_text(encoding="utf-8")
    x, y, w, h = cell
    assert f'width="{w * 4.0:.2f}" height="{h * 4.0:.2f}"' in svg, name
    if tooltip is not None:   # (as Polarity's Gesture Loop: an image with its own hover help)
        return obj(1719, "image_panel_item", {
            "layout_settings#6226": layout(x, y, w, h), "is_visible#6309": v("Bool", True),
            "is_enabled#6310": v("Bool", True), "tooltip_text#6867": v("String", tooltip),
            "help_id#10543": v("String", ""), "help_location#10546": v("Byte", 0),
            "horizontal_alignment#6400": v("Byte", 1), "vertical_alignment#6401": v("Byte", 1),
            "filename#6258": v("String", ""), "svg_data#6259": v("String", svg), "color#6521": v("Byte", 6),
            "scale#6767": v("Double", 1.0), "opacity#6768": v("Double", 1.0),
        })
    return obj(1719, "image_panel_item", {
        "layout_settings#6226": layout(x, y, w, h), "is_visible#6309": v("Bool", True),
        "svg_data#6259": v("String", svg), "horizontal_alignment#6400": v("Byte", 1),
        "vertical_alignment#6401": v("Byte", 1), "scale#6767": v("Double", 1.0),
        "opacity#6768": v("Double", 1.0),
    })


def num(x):
    """A number for a panel expression, never in exponent form (Bitwig refuses the minus sign)."""
    text = f"{x:.9g}"
    if "e" in text:
        text = f"{x:.12f}".rstrip("0").rstrip(".")
    assert not text.startswith("-"), x
    return text


def nearest_conditions(param, m):
    """For each of m positions evenly over the knob's travel (log travel for D_LOG), the panel
    expression true while the value is nearest to it. Bitwig refuses negative numbers in
    expressions: a range below zero is shifted (PID + 24 > ...)."""
    pid, lo, hi, domain = param[0], param[4], param[5], param[10]
    shift = -lo if lo < 0 else 0.0
    term = f"{pid} + {num(shift)}" if shift else pid

    def value(f):
        if domain == D_LOG:
            return math.exp(math.log(lo) + (math.log(hi) - math.log(lo)) * f)
        return lo + (hi - lo) * f

    # nudged off round numbers: a value exactly on an edge would show no pointer
    edges = [value((k + 0.5) / (m - 1) + 3.1415926e-6) + shift for k in range(m - 1)]
    out = []
    for k in range(m):
        parts = ([f"{term} > {num(edges[k - 1])}"] if k else []) + ([f"{term} < {num(edges[k])}"] if k < m - 1 else [])
        out.append(" && ".join(parts))
    return out


def metadata(revision):
    fields = {
        "application_version_name": v("String", VERSION), "branch": v("String", ""),
        "comment": v("String", ""), "creator": v("String", CREATOR),
        "device_category": v("String", "Synth"), "device_creator": v("String", CREATOR),
        "device_description": v("String", DESCRIPTION), "device_id": v("String", UUID),
        "device_name": v("String", NAME), "device_type": v("String", "note_to_audio"),
        "device_uuid": v("Uuid", UUID), "has_audio_input": v("Bool", False),
        "has_audio_output": v("Bool", True), "has_note_input": v("Bool", True),
        "has_note_output": v("Bool", False), "preset_name": v("String", NAME),
        "revision_id": v("String", revision), "revision_no": v("Int32", 1),
        "suggest_for_audio_input": v("Bool", False), "suggest_for_note_input": v("Bool", True),
        "tags": v("String", KEYWORDS), "type": v("String", "application/bitwig-device"),
    }
    return {**obj(4, "meta", fields), "wide_names": [False] * len(fields)}


def check_backward_refs(root):
    """Bitwig resolves references while reading (depth-first, fields in order): a reference
    may only name an object already started."""
    started = 0

    def walk(item):
        nonlocal started
        started += 1
        for key, entry in item.get("fields", {}).items():
            kind, val = entry.get("type"), entry.get("value")
            if kind == "ObjectRef" and val > started:
                raise SystemExit(f"forward ObjectRef {val} in {item.get('class_name')}.{key}")
            if kind == "Object" and isinstance(val, dict):
                walk(val)
            elif kind == "ObjectList":
                for element in val:
                    if isinstance(element.get("Object"), dict):
                        walk(element["Object"])

    walk(root)


def document(voice_binary, legato_binary=None):
    bindings = []

    def ref(target):
        wrapper = v("ObjectRef", 0)
        bindings.append((wrapper, target))
        return wrapper

    def wire(target, port=0):
        entry = connection(port=port)
        entry["Object"]["fields"]["source_component#248"] = ref(target)
        return entry

    audio_proxy = proxy_in(note=False)
    note_proxy = proxy_in(note=True)
    # The note path into the voices (FILAR's classes; the codec knows them by id only).
    note_input = obj(1435, "", {
        "settings#6194": settings([wire(note_proxy)]),
        "channel_count#607": v("Byte", 0), "oversampling#608": v("Byte", 0),
    })
    voice_manager = obj(350, "", {
        "settings#6194": settings([wire(note_input)], poly=True),
        "channel_count#607": v("Byte", 0), "oversampling#608": v("Byte", 0),
        "note_priority#16599": v("Byte", 0),
    })
    atoms = {p[0]: decimal_atom(p[0], *p[2:]) for p in PARAMS}
    switches = {sw[0]: indexed_atom(sw[0], sw[2], sw[3], sw[4]) for sw in SWITCHES}

    inputs = [nitro_port("note_in", 0, 0, 2, event=NOTE_EVENT)]
    inputs += [nitro_port(p[1], 1 + i, 1, 1) for i, p in enumerate(PARAMS)]
    inputs += [nitro_port(sw[1], 1 + len(PARAMS) + i, 1, 3) for i, sw in enumerate(SWITCHES)]
    voice = obj(1721, "nitro_atom", {
        "settings#6194": settings([wire(voice_manager, 8)] + [wire(atoms[p[0]]) for p in PARAMS]
                                + [wire(switches[sw[0]]) for sw in SWITCHES], poly=True),
        "channel_count#607": v("Byte", 0), "oversampling#608": v("Byte", 0),
        "fft_order#6567": v("Byte", 0), "code_storage#10421": v("ByteArray", [0, *voice_binary]),
        "is_code_storage_binary_ast#14616": v("Bool", True),
        "use_code_path#11360": v("Bool", False), "code_path#11357": v("String", ""),
        "nitro_inputs#15756": v("ObjectList", owned(*inputs)),
        "nitro_outputs#15757": v("ObjectList", owned(
            nitro_port("out_lr", 0, 2, 1, output=True), nitro_port("voice_active", 1, 1, 1, output=True))),
    })
    voice_mixer = obj(313, "", {
        "settings#6194": settings([wire(voice, 0), wire(voice, 1)], poly=True),
        "channel_count#607": v("Byte", 3), "oversampling#608": v("Byte", 0),
        "gate_is_audio#7235": v("Bool", True),
    })
    legato = []
    if LEGATO_VOICE:
        # the same ports as a polyphonic voice, its notes straight from the note input (as
        # KickForge's phase core), plus poly_in: the voices' sum
        legato_inputs = [nitro_port("note_in", 0, 1, 2, event="NoteEvent")]
        legato_inputs += [nitro_port(p[1], 1 + i, 1, 1) for i, p in enumerate(PARAMS)]
        legato_inputs += [nitro_port(sw[1], 1 + len(PARAMS) + i, 1, 3) for i, sw in enumerate(SWITCHES)]
        legato_inputs.append(nitro_port("poly_in", 1 + len(PARAMS) + len(SWITCHES), 2, 1))
        legato = [obj(1721, "nitro_atom", {
            "settings#6194": settings([wire(note_proxy)] + [wire(atoms[p[0]]) for p in PARAMS]
                                    + [wire(switches[sw[0]]) for sw in SWITCHES] + [wire(voice_mixer)]),
            "channel_count#607": v("Byte", 0), "oversampling#608": v("Byte", 0),
            "fft_order#6567": v("Byte", 0), "code_storage#10421": v("ByteArray", [0, *legato_binary]),
            "is_code_storage_binary_ast#14616": v("Bool", True),
            "use_code_path#11360": v("Bool", False), "code_path#11357": v("String", ""),
            "nitro_inputs#15756": v("ObjectList", owned(*legato_inputs)),
            "nitro_outputs#15757": v("ObjectList", owned(
                nitro_port("out_lr", 0, 2, 1, output=True), nitro_port("voice_active", 1, 1, 1, output=True))),
        })]
    gain = obj(303, "constant_multiply_atom", {
        "settings#6194": settings([wire(legato[0] if legato else voice_mixer)]),
        "channel_count#607": v("Byte", 0), "oversampling#608": v("Byte", 0),
        "constant_value#750": v("Double", 1.0),
    })
    output_proxy = proxy_out([wire(gain)])

    items, expressions = [], []
    if PANEL_ART:
        import layout as art
        cells = art_cells()
        by_id = {p[0]: p for p in PARAMS}
        assert set(art.KNOBS) == set(by_id), set(art.KNOBS) ^ set(by_id)
        def visible_if(item, condition):
            expressions.append(obj(1728, "panel_expression", {
                "expression#6274": v("String", condition), "attribute_id#6316": v("Int16", 6309),
                "panel_item#6275": ref(item),
            }))

        def shown(name, condition):
            item = image(name, cells[name])
            items.append(item)
            visible_if(item, condition)

        for key in art.KNOBS:
            items.append(knob(ref(atoms[key]), "", TIPS[key], *art.knob_cell(key)))
        assert set(art.BUTTONS) == set(switches), set(art.BUTTONS) ^ set(switches)
        for sw in SWITCHES:
            for state in (0, 1):
                group = toggle_group(ref(switches[sw[0]]), sw[5], *art.button_group_cell(sw[0], state))
                items.append(group)
                visible_if(group, f"{sw[0]} == {state}")
        items.append(image("bg", cells["bg"]))

        for key in art.KNOBS:
            for k, condition in enumerate(nearest_conditions(by_id[key], art.pointers(key))):
                shown(f"ptr_{key}_{k}", condition)
        model = nearest_conditions(by_id["MODEL"], len(art.MODELS))
        for k, condition in enumerate(model):
            shown(f"led_{k}", condition)
            shown(f"name_{k}", condition)
        for sw in SWITCHES:
            for state in (0, 1):
                shown(f"{sw[0].lower()}_{state}", f"{sw[0]} == {state}")
        # hover help over each model's icon and LED (its name): last, on top
        for k, name in enumerate(art.MODELS):
            items.append(image(f"tip_{k}", cells[f"tip_{k}"], name[0].upper() + name[1:]))
        width, height = art.W, art.H
    else:
        for row, keys in enumerate(ROWS):
            x0 = 2 + (PANEL_W - 4 - KNOB_W * len(keys)) // 2
            for col, key in enumerate(keys):
                p = next(p for p in PARAMS if p[0] == key)
                items.append(knob(ref(atoms[key]), p[3], TIPS[key], x0 + col * KNOB_W, 3 + row * (KNOB_H + 12)))
        items.append(label(FOOTER, 2, PANEL_H - 5, PANEL_W - 4))
        width, height = PANEL_W, PANEL_H
    main = panel("Main", items, width, height, expressions)

    body = obj(151, "device_contents", {
        "proxy_in_ports#177": v("ObjectList", owned(audio_proxy, note_proxy)),
        "child_components#173": v("ObjectList", owned(
            note_input, voice_manager, *atoms.values(), *switches.values(), voice, voice_mixer, *legato, gain)),
        "panels#6213": v("ObjectList", owned(main)),
        "proxy_out_ports#178": v("ObjectList", owned(output_proxy)),
        "device_UUID#385": v("Uuid", UUID), "device_name#386": v("String", NAME),
        "description#2057": v("String", DESCRIPTION), "creator#387": v("String", CREATOR),
        "category#390": v("String", "Synth"),
        "suggest_for_note_input#4846": v("Bool", True), "suggest_for_audio_input#4847": v("Bool", False),
        "settings#6194": v("NullObject"), "fft_order#6566": v("Byte", 0),
        "analysis_fft_order#11047": v("Byte", 11), "analysis_fft_fall_speed#11110": v("Byte", 1),
        "device_revision#13647": v("Byte", 1), "sleep_level_threshold#1977": v("Double", -96.0),
        "sleep_level_timeout#1978": v("Double", 0.55), "prevent_sleep#14608": v("Bool", False),
        "comment#388": v("String", ""), "keywords#389": v("String", KEYWORDS),
        "device_type#391": v("Byte", 2), "has_been_modified#392": v("Bool", True),
        "color_tint#13354": v("Color", [0.0, 0.0, 0.0, 0.0]),
        "header_area_panel#6417": v("NullObject"), "maximized_panel#7549": v("NullObject"),
        "synth_display_panel#10713": v("NullObject"), "synth_overview_panel#10727": v("NullObject"),
        "mixer_eq_panel#10992": v("NullObject"), "is_allowed_to_show_maximized_panel#10663": v("Bool", True),
    })

    ids = {id(item): index for index, item in enumerate(iter_owned_objects(body), 1)}
    for wrapper, target in bindings:
        wrapper["value"] = ids[id(target)]
    check_backward_refs(body)

    revision = hashlib.sha1(f"{UUID}/{REVISION_TAG}".encode()).hexdigest()
    return {
        "header": {"format_version": 3, "serialization_format": 2, "document_version": 207,
                   "object_offset": 0, "resources_offset": 0, "flags": 0},
        "metadata": metadata(revision), "body": body,
        "meta_nonce": "0" * 32, "body_nonce": "0" * 32,
    }


def legato_source(voice_src):
    """The legato voice's source: the voice's, its <legato voice> lines switched on."""
    text = voice_src.read_text()
    reps = [("// <legato voice> ", ""),
            ("legato_voice = false;   // <legato voice flag>", "legato_voice = true;"),
            ("out_lr = <l, r>;   // <legato out>", "out_lr = <l + poly_in[0], r + poly_in[1]>;")]
    for a, b in reps:
        assert text.count(a) == 1, a
        text = text.replace(a, b)
    out = voice_src.with_name(voice_src.stem + "_legato.nitro")
    out.write_text(text)
    return out


def main() -> int:
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("--device", choices=("va", "plaits"), default="va")
    cli.add_argument("--out", type=Path)
    cli.add_argument("--json", type=Path, help="also write the document JSON here")
    cli.add_argument("--regen-art", action="store_true",
                     help="redraw the panel art (panel/make_panel_art.py: pycairo, and Blender renders in "
                          "panel/render*/ for the 3D look) instead of using the finished art in panel/out*/")
    cli.add_argument("--skin", choices=("classic", "mist"), default="classic",
                     help="Macro 24's panel: classic, or mist (Macro 24 Mist, its own device)")
    args = cli.parse_args()
    if args.device == "plaits":
        globals().update(PLAITS)
        if args.skin != "classic":
            globals().update(PLAITS_SKINS[args.skin])
        os.environ["MACRO24_SKIN"] = args.skin       # read by panel/layout.py
        globals()["ART_OUT"] = "out" if args.skin == "classic" else f"out_{args.skin}"
    if args.out is None:
        args.out = HERE / "build" / f"{NAME}.bwdevice"
    out = args.out.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    if PANEL_ART and (args.regen_art or not (ART / ART_OUT).is_dir()):
        subprocess.run([sys.executable, "-I", str(ART / "make_panel_art.py")], check=True)
    voice_src = HERE / "build" / f"{VOICE}.nitro"
    subprocess.run([sys.executable, "-I", str(HERE / "build_nitro.py"), str(HERE / f"nitro/{VOICE}.nitro.in"),
                    str(voice_src), "--tuning", "host", "--block", "12"], check=True)
    with TemporaryDirectory(dir=out.parent) as tmp:
        tmp = Path(tmp)
        binary = tmp / "voice.nitrobin"
        compiler_profiles.compile_source(voice_src, binary, INPUTS)
        legato_binary = None
        if LEGATO_VOICE:
            legato_binary = tmp / "legato.nitrobin"
            compiler_profiles.compile_source(legato_source(voice_src), legato_binary, INPUTS)
            legato_binary = legato_binary.read_bytes()
        doc = document(binary.read_bytes(), legato_binary)
        source = tmp / "device.json"
        source.write_text(json.dumps(doc, ensure_ascii=False), encoding="utf-8")
        if args.json:
            args.json.write_text(json.dumps(doc, ensure_ascii=False, indent=1), encoding="utf-8")
        candidate = tmp / out.name
        result = subprocess.run([str(CODEC), "from-json", str(source), str(candidate)],
                                capture_output=True, text=True, timeout=300)
        if result.returncode:
            raise SystemExit(f"codec failed: {result.stderr or result.stdout}")
        candidate.replace(out)
    print(f"{hashlib.sha256(out.read_bytes()).hexdigest()}  {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
