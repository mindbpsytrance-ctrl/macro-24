"""Macro 24's panel layout, shared by make_panel_art.py (draws it) and build_device.py (places
the native controls and the art, writes the panel expressions).

Grid units: Bitwig's device panel grid, 4 SVG px per unit, 53 units high. Every image is drawn
in panel coordinates and cut to its cell (an integer rectangle), so the pieces line up.

The look follows the module's panel style (white panel, striped band, bold capitals, round
coloured model icons beside their LEDs, dotted links, the dark output box); all the drawing
here is our own.
"""

import os

# The skin: "classic" (Macro 24, the module's light grey) or "mist" (Macro 24 Mist: a paler
# look, a pale grey-blue panel, a slate box, Macro 24's chevron band, dots at the ends of each knob's
# travel; the same knobs and light). Set by build_device.py --skin through MACRO24_SKIN, read
# by the three panel scripts (Blender included); each skin draws and renders into its own
# folders.
SKIN = os.environ.get("MACRO24_SKIN", "classic")
assert SKIN in ("classic", "mist"), SKIN
OUT_DIR = "out" if SKIN == "classic" else f"out_{SKIN}"
RENDER_DIR = "render" if SKIN == "classic" else f"render_{SKIN}"

PX_PER_UNIT = 4.0
W, H = 160, 53   # v13: 12 units wider for GLIDE (148 before)

INK = (0x23 / 255, 0x1F / 255, 0x20 / 255)
PANEL = (0.905, 0.905, 0.91)   # the module's light grey
STRIPE = (0.741, 0.736, 0.738)
BOX = (0.396, 0.385, 0.388)
if SKIN == "mist":                  # a paler grey-blue palette
    INK = (0.12, 0.14, 0.17)
    PANEL = (0.858, 0.874, 0.890)   # mist: a pale grey with a little blue
    STRIPE = (0.690, 0.715, 0.745)
    BOX = (0.235, 0.275, 0.322)     # slate
# the three banks of eight models: 0-7 (the newer ones), 8-15, 16-23
BANK = [(0.94, 0.62, 0.05), (0.0116, 0.639, 0.673), (0.859, 0.157, 0.367)]

MODELS = ("VA filter", "phase distortion", "6-op FM A", "6-op FM B", "6-op FM C", "wave terrain",
          "string machine", "chiptune", "virtual analog", "waveshaper", "2-op FM", "formant / grain",
          "additive", "wavetable", "chords", "speech", "swarm", "filtered noise", "particles",
          "string", "modal", "bass drum", "snare drum", "hi-hat")

# knob preset id -> (style, box x, box y, cell size, label, label position); v9: cells 2 units
# larger than v8 (the attenuverters' knob 13% larger in a cell 2 larger), centres kept
# light: a pale cap with a dark pointer; dark: a small black attenuverter with a white one.
# The label is drawn centred at (x, y) (its cap height's middle), None: no label.
KNOBS = {
    "MODEL": ("light", 30, 15, 12, "MODEL", (36, 28.8)),
    "TUNE": ("light", 51, 4, 14, "TUNE", (58, 19.5)),
    "HARMONICS": ("light", 83, 4, 14, "HARMONICS", (90, 19.5)),
    "TIMBRE": ("light", 52, 21, 12, "TIMBRE", (58, 34.2)),
    "MORPH": ("light", 84, 21, 12, "MORPH", (90, 34.2)),
    "TIMBRE_AMOUNT": ("dark", 54, 38, 8, None, None),
    "FM_AMOUNT": ("dark", 70, 38, 8, "FM", (74, 35.6)),
    "MORPH_AMOUNT": ("dark", 86, 38, 8, None, None),
    "DECAY": ("light", 114, 5, 10, "DECAY", (119, 16.4)),
    "LPG_COLOUR": ("light", 140, 5, 10, "COLOUR", (145, 16.4)),
    "VELOCITY": ("light", 114, 19, 10, "VELOCITY", (119, 30.4)),
    "RELEASE": ("light", 140, 19, 10, "RELEASE", (145, 30.4)),
    "AUX_MIX": ("light", 111, 39, 10, None, None),
    "GLIDE": ("light", 129, 39, 10, None, None),     # the legato voice's slide, beside LEGATO
    "LEVEL": ("light", 143, 39, 10, None, None),
}
# v13: the attenuverters drawn 0.82 of their cell (about 4.5 units across), true to the module's
# proportions (attenuverters about 8 mm, TIMBRE / MORPH 18 mm, FREQUENCY / HARMONICS 21 mm, read
# off the panel's drawing); the cell (the native knob's hit area) stays 8.
DARK_SCALE = 0.82
POINTERS = 71            # positions over a knob's 300 degrees (4.3 degrees apart: 41 felt notched)
POINTERS_OF = {"MODEL": len(MODELS)}   # the model knob points at each model
SWEEP = 300.0            # degrees, centred on 12 o'clock

# Model matrix, as the module: one column of 8 LEDs between the icons, each LED lit in the
# selected model's bank colour; icons of the banks 0-7 and 8-15 on the left, 16-23 on the right.
ROW_Y0, ROW_PITCH = 8, 5
ICON_X = (5, 11, 23)
LED_X = 17
ICON_R = 1.9
LED_R = 1.0


def model_icon_centre(k):
    bank, row = divmod(k, 8)
    return ICON_X[bank], ROW_Y0 + row * ROW_PITCH


def model_led_centre(k):
    """The LED of model k's row (shared by the row's three models)."""
    _, y = model_icon_centre(k)
    return LED_X, y


def led_cell(k):
    x, y = model_led_centre(k)
    return (x - 2, y - 2, 4, 4)


NAME_CELL = (2, 45, 42, 6)     # the model's name, under the matrix
OUT_BOX = (106, 34, 50, 17)    # the dark output box (OUT / AUX mix, LEGATO, GLIDE, level)


def pointers(key):
    return POINTERS_OF.get(key, POINTERS)


def knob_cell(key):
    _, x, y, d, _, _ = KNOBS[key]
    return (x, y, d, d)


def tip_cell(k):
    """The hover area of model k: its icon."""
    x, y = model_icon_centre(k)
    return (x - 2, y - 2, 4, 4)


RENDER_SCALE = 8      # px per grid unit of the Blender renders (2x Bitwig's 4)
PRINT_SCALE = 16      # px per grid unit of the panel's printed layer (Blender's texture)


# The push buttons: a round black button and its LED, as the module's model buttons. ART holds
# both drawings (one image per state); HIT is the button, where a native two-button group
# lies so that its other state's half is under it (KickForge's toggle trick): a click on the
# button always turns it over. SUSTAIN under the model knob; LEGATO in the dark output box,
# between the OUT / AUX and GLIDE knobs (its label white).
BUTTONS = {
    "SUSTAIN": {"button": (37.0, 37.0, 1.9), "led": (41.6, 37.0), "label": (39.0, 42.4),
                "art": (33, 34, 11, 6), "hit": (35, 35, 4, 4), "on_dark": False},
    "LEGATO": {"button": (124.5, 44.6, 1.7), "led": (124.5, 40.4), "label": (124.5, 49.3),
               "art": (121, 38, 7, 9), "hit": (123, 43, 3, 3), "on_dark": True},
}
SUSTAIN_BUTTON = BUTTONS["SUSTAIN"]["button"]
SUSTAIN_LED = BUTTONS["SUSTAIN"]["led"]
SUSTAIN_LABEL = BUTTONS["SUSTAIN"]["label"]
SUSTAIN_ART_CELL = BUTTONS["SUSTAIN"]["art"]
SUSTAIN_HIT = BUTTONS["SUSTAIN"]["hit"]


def button_group_cell(key, state):
    """Where the native Off | On group of button `key` lies while it is in `state`."""
    x, y, w, h = BUTTONS[key]["hit"]
    return (x - w, y, 2 * w, h) if state == 0 else (x, y, 2 * w, h)


def sustain_group_cell(state):
    return button_group_cell("SUSTAIN", state)


# The wordmark, over the MODEL knob: MACRO 24, a line morphing from a sine to a square (the
# macro oscillator), 24 MODELS under it.
LOGO = (37.0, 6.9)          # the wordmark's centre
LOGO_WAVE = (29.5, 44.5, 10.0, 0.7)   # from x, to x, y, amplitude
LOGO_SUB = (37.0, 12.9)
