"""Draws Macro 24's panel art (layout.py) into SVGs for build_device.py: out/<name>.svg, each
exactly its cell's size, with out/cells.json (name -> [x, y, w, h] in grid units).

  bg              the whole panel, opaque (JPEG): it covers the native knobs, which still take
                  the mouse (images are not interactive)
  ptr_<KEY>_<k>   knob KEY's pointer at position k (transparent PNG cropped to the pointer)
  led_<k>         model k's LED lit
  name_<k>        model k's name under the matrix

Every piece is drawn in panel coordinates (grid units) by the same functions and cut to its
cell. Rendered at SCALE px per unit (2x Bitwig's 4) for high-density screens.

usage: python3 -I make_panel_art.py [--preview PNG]
"""
from __future__ import annotations

import argparse
import base64
import io
import json
import math
import sys
from pathlib import Path

import cairo
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import layout as L  # noqa: E402

OUT = HERE / L.OUT_DIR
SCALE = 8.0
FONT = "Inter Nerd Font Propo"


# ---------------------------------------------------------------- drawing primitives

def text(c, s, x, y, size, colour=L.INK, align="centre", tracking=0.06):
    """Bold capitals centred on (x, y) (the middle of the cap height)."""
    c.select_font_face(FONT, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
    c.set_font_size(size)
    cap = c.text_extents("H").height
    widths = [c.text_extents(ch).x_advance for ch in s]
    total = sum(widths) + tracking * size * (len(s) - 1)
    x0 = x - total / 2 if align == "centre" else (x - total if align == "right" else x)
    c.set_source_rgb(*colour)
    for ch, w in zip(s, widths):
        c.move_to(x0, y + cap / 2)
        c.show_text(ch)
        x0 += w + tracking * size
    return total


def disc(c, x, y, r, colour, alpha=1.0):
    c.arc(x, y, r, 0, 2 * math.pi)
    c.set_source_rgba(*colour, alpha)
    c.fill()


def dotted(c, points, step=0.85, r=0.2, colour=L.INK):
    """Round dots along a polyline, as the module's dotted links."""
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        n = max(1, round(math.hypot(x1 - x0, y1 - y0) / step))
        for i in range(n + (1 if (x1, y1) == points[-1] else 0)):
            t = i / n
            disc(c, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r, colour)


def angle(key, k):
    m = L.pointers(key)
    return math.radians(-L.SWEEP / 2 + L.SWEEP * k / (m - 1))


def knob_centre(key):
    style, x, y, d, _, _ = L.KNOBS[key]
    return x + d / 2, y + d / 2, d * (L.DARK_SCALE if style == "dark" else 1.0)   # (drawn size)


def knob_body(c, key):
    style, *_ = L.KNOBS[key]
    x, y, d = knob_centre(key)
    r = d / 2
    # soft shadow
    for i in range(6):
        disc(c, x, y + 0.05 * d, r * (1.0 + 0.025 * (6 - i)), (0, 0, 0), 0.035)
    if style == "light":
        skirt = cairo.RadialGradient(x - 0.2 * r, y - 0.3 * r, 0.1 * r, x, y, r)
        skirt.add_color_stop_rgb(0, 0.97, 0.97, 0.965)
        skirt.add_color_stop_rgb(1, 0.80, 0.80, 0.79)
        c.arc(x, y, r * 0.97, 0, 2 * math.pi)
        c.set_source(skirt)
        c.fill_preserve()
        c.set_source_rgb(0.62, 0.62, 0.61)
        c.set_line_width(0.025 * d)
        c.stroke()
        # grip: fine ridges round the skirt
        c.set_line_width(0.012 * d)
        c.set_source_rgba(0.55, 0.55, 0.54, 0.55)
        for i in range(48):
            a = 2 * math.pi * i / 48
            c.move_to(x + math.sin(a) * r * 0.80, y - math.cos(a) * r * 0.80)
            c.line_to(x + math.sin(a) * r * 0.93, y - math.cos(a) * r * 0.93)
        c.stroke()
        cap = cairo.LinearGradient(x, y - 0.75 * r, x, y + 0.75 * r)
        cap.add_color_stop_rgb(0, 1.0, 1.0, 1.0)
        cap.add_color_stop_rgb(1, 0.86, 0.86, 0.855)
        c.arc(x, y, r * 0.74, 0, 2 * math.pi)
        c.set_source(cap)
        c.fill_preserve()
        c.set_source_rgb(0.72, 0.72, 0.71)
        c.set_line_width(0.015 * d)
        c.stroke()
    else:
        body = cairo.RadialGradient(x - 0.2 * r, y - 0.3 * r, 0.1 * r, x, y, r)
        body.add_color_stop_rgb(0, 0.33, 0.33, 0.33)
        body.add_color_stop_rgb(1, 0.10, 0.10, 0.10)
        c.arc(x, y, r * 0.95, 0, 2 * math.pi)
        c.set_source(body)
        c.fill()
        c.arc(x, y, r * 0.62, 0, 2 * math.pi)
        c.set_source_rgb(0.20, 0.20, 0.20)
        c.fill()


def knob_pointer(c, key, k):
    style, *_ = L.KNOBS[key]
    x, y, d = knob_centre(key)
    a = angle(key, k)
    sx, sy = math.sin(a), -math.cos(a)
    inner, outer = (0.10, 0.45) if style == "light" else (0.05, 0.44)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_width(0.075 * d if style == "light" else 0.09 * d)
    c.set_source_rgb(*(L.INK if style == "light" else (0.97, 0.97, 0.97)))
    c.move_to(x + sx * inner * d, y + sy * inner * d)
    c.line_to(x + sx * outer * d, y + sy * outer * d)
    c.stroke()


# ---------------------------------------------------------------- model icons (our own pictograms)

def icon(c, k):
    """Model k: a disc in its bank's colour with a white pictogram, drawn in a [-1, 1] box."""
    x, y = L.model_icon_centre(k)
    disc(c, x, y, L.ICON_R, L.BANK[k // 8])
    c.save()
    c.translate(x, y)
    s = L.ICON_R * 0.58
    c.scale(s, s)
    c.set_source_rgb(1, 1, 1)
    c.set_line_width(0.22)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    PICTOGRAMS[k](c)
    c.restore()


def curve(c, f, x0=-1.0, x1=1.0, n=40):
    for i in range(n + 1):
        t = x0 + (x1 - x0) * i / n
        (c.move_to if i == 0 else c.line_to)(t, -f(t))
    c.stroke()


def dot(c, x, y, r):
    c.arc(x, y, r, 0, 2 * math.pi)
    c.fill()


def p_vafilter(c):     # a low-pass response with its resonant peak
    curve(c, lambda t: 0.25 + 0.55 * math.exp(-((t - 0.15) / 0.18) ** 2) if t < 0.15 else
          0.25 + 0.55 * math.exp(-((t - 0.15) / 0.18) ** 2) - 1.3 * (t - 0.15) ** 1.2)


def p_phasedist(c):    # a sine bent towards a saw
    curve(c, lambda t: 0.75 * math.sin(math.pi * ((t + 1) / 2) ** 0.55 * 2))


def p_sixop(letter):
    def draw(c):        # six operators round the bank's letter
        for i in range(6):
            a = 2 * math.pi * i / 6
            dot(c, 0.85 * math.sin(a), -0.85 * math.cos(a), 0.15)
        c.save()
        c.scale(1 / 0.75, 1 / 0.75)
        c.select_font_face(FONT, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
        c.set_font_size(1.0)
        e = c.text_extents(letter)
        c.move_to(-e.x_bearing - e.width / 2, -e.y_bearing - e.height / 2)
        c.show_text(letter)
        c.restore()
    return draw


def p_terrain(c):      # two rolling ridges of a terrain
    curve(c, lambda t: 0.35 + 0.25 * math.sin(3.2 * t))
    curve(c, lambda t: -0.3 + 0.25 * math.sin(3.2 * t + 1.6))


def p_strmach(c):      # three detuned voices of an ensemble
    for i, dy in enumerate((-0.5, 0.0, 0.5)):
        curve(c, lambda t, dy=dy, i=i: dy + 0.18 * math.sin(4.5 * t + i), -0.85, 0.85)


def p_chiptune(c):     # an arpeggio's steps
    pts = [(-0.95, 0.6), (-0.5, 0.6), (-0.5, 0.05), (-0.05, 0.05), (-0.05, -0.5), (0.4, -0.5),
           (0.4, 0.6), (0.9, 0.6)]
    for i, (px, py) in enumerate(pts):
        (c.move_to if i == 0 else c.line_to)(px, py)
    c.stroke()


def p_va(c):           # a square half, a saw half
    for i, (px, py) in enumerate([(-0.95, 0.5), (-0.95, -0.5), (-0.45, -0.5), (-0.45, 0.5), (0.0, 0.5),
                                  (0.5, -0.5), (0.5, 0.5), (0.95, -0.1)]):
        (c.move_to if i == 0 else c.line_to)(px, py)
    c.stroke()


def p_waveshaper(c):   # a folded sine
    curve(c, lambda t: 0.7 * math.sin(2.2 * math.sin(math.pi * t)) * 0.95)


def p_fm2(c):          # a carrier squeezed by its modulator
    curve(c, lambda t: 0.6 * math.sin(math.pi * 2.0 * (t + 0.35 * math.sin(math.pi * t))), n=60)


def p_grain(c):        # bursts of a formant, decaying
    for i, x0 in enumerate((-0.9, -0.15, 0.6)):
        curve(c, lambda t, x0=x0: 0.65 * math.exp(-3.5 * (t - x0)) * math.sin(16 * (t - x0)), x0, x0 + 0.5, 20)


def p_additive(c):     # partials
    for i, hgt in enumerate((1.4, 1.0, 0.75, 0.5, 0.3)):
        x = -0.8 + 0.4 * i
        c.move_to(x, 0.7)
        c.line_to(x, 0.7 - hgt)
    c.stroke()


def p_wavetable(c):    # waves stacked into a table
    for i in range(3):
        d = 0.3 * i
        curve(c, lambda t, d=d: 0.25 * math.sin(math.pi * (t + 0.25 * (2 - i))) + 0.45 - d - 0.0 * t,
              -0.9 + d, 0.5 + d, 20)


def p_chords(c):       # three notes stacked
    for i, (px, py) in enumerate(((-0.35, 0.55), (0.0, 0.0), (0.35, -0.55))):
        c.save()
        c.translate(px, py)
        c.scale(1.0, 0.75)
        dot(c, 0, 0, 0.32)
        c.restore()


def p_speech(c):       # a speech balloon
    c.move_to(-0.55, -0.7)
    c.line_to(0.55, -0.7)
    c.curve_to(0.95, -0.7, 0.95, 0.3, 0.55, 0.3)
    c.line_to(-0.1, 0.3)
    c.line_to(-0.5, 0.75)
    c.line_to(-0.45, 0.3)
    c.curve_to(-0.95, 0.3, -0.95, -0.7, -0.55, -0.7)
    c.close_path()
    c.stroke()


def p_swarm(c):        # a cloud of voices
    for px, py, r in ((-0.6, -0.35, 0.16), (-0.15, -0.65, 0.13), (0.4, -0.45, 0.17), (0.7, 0.1, 0.12),
                      (0.2, 0.05, 0.15), (-0.35, 0.2, 0.14), (-0.75, 0.55, 0.11), (0.0, 0.65, 0.16),
                      (0.55, 0.6, 0.12)):
        dot(c, px, py, r)


def p_noise(c):        # noise under a band-pass hump
    pts = [(-0.95, 0.1), (-0.8, -0.2), (-0.65, 0.3), (-0.5, -0.45), (-0.35, 0.4), (-0.2, -0.6), (-0.05, 0.55),
           (0.1, -0.5), (0.25, 0.35), (0.4, -0.4), (0.55, 0.25), (0.7, -0.15), (0.85, 0.1), (0.95, -0.05)]
    for i, (px, py) in enumerate(pts):
        (c.move_to if i == 0 else c.line_to)(px, py)
    c.stroke()


def p_particles(c):    # a spark and its specks
    for a in range(4):
        t = math.pi / 4 * a
        c.move_to(-0.25 + 0.5 * math.cos(t), -0.2 + 0.5 * math.sin(t))
        c.line_to(-0.25 - 0.5 * math.cos(t), -0.2 - 0.5 * math.sin(t))
    c.stroke()
    dot(c, 0.6, 0.55, 0.14)
    dot(c, 0.75, -0.5, 0.1)
    dot(c, -0.6, 0.7, 0.1)


def p_string(c):       # a plucked string between its bridges
    c.move_to(-0.9, 0.35)
    c.line_to(-0.2, -0.45)
    c.line_to(0.9, 0.35)
    c.stroke()
    dot(c, -0.9, 0.35, 0.17)
    dot(c, 0.9, 0.35, 0.17)


def p_modal(c):        # a struck bar ringing
    for r in (0.3, 0.6, 0.9):
        c.arc(0, 0.15, r, math.pi * 1.15, math.pi * 1.85)
        c.stroke()
    dot(c, 0, 0.15, 0.17)


def p_bd(c):           # a kick drum, head on
    c.arc(0, 0, 0.8, 0, 2 * math.pi)
    c.stroke()
    dot(c, 0, 0, 0.28)


def p_sd(c):           # a snare, side on, its wires
    c.rectangle(-0.8, -0.45, 1.6, 0.6)
    c.stroke()
    for i, x in enumerate((-0.7, -0.35, 0.0, 0.35, 0.7)):
        (c.move_to if i == 0 else c.line_to)(x, 0.55 + (0.15 if i % 2 else 0.0))
    c.stroke()


def p_hh(c):           # a pair of hi-hat cymbals
    for dy in (-0.25, 0.25):
        c.move_to(-0.9, dy + 0.12)
        c.curve_to(-0.4, dy - 0.25, 0.4, dy - 0.25, 0.9, dy + 0.12)
        c.stroke()
    c.move_to(0, -0.85)
    c.line_to(0, 0.85)
    c.stroke()


PICTOGRAMS = [p_vafilter, p_phasedist, p_sixop("A"), p_sixop("B"), p_sixop("C"), p_terrain, p_strmach,
              p_chiptune, p_va, p_waveshaper, p_fm2, p_grain, p_additive, p_wavetable, p_chords, p_speech,
              p_swarm, p_noise, p_particles, p_string, p_modal, p_bd, p_sd, p_hh]
assert len(PICTOGRAMS) == len(L.MODELS)


def led(c, k, lit):
    x, y = L.model_led_centre(k)
    if lit:
        colour = L.BANK[k // 8]
        for i in range(8):
            disc(c, x, y, L.LED_R * (2.4 - 0.17 * i), colour, 0.07)
        disc(c, x, y, L.LED_R, colour)
        disc(c, x - 0.2, y - 0.25, L.LED_R * 0.35, (1, 1, 1), 0.7)
    else:
        disc(c, x, y, L.LED_R * 1.2, (0.70, 0.70, 0.69))
        disc(c, x, y, L.LED_R, (0.88, 0.88, 0.87))


def push_button(c, key, on):
    """A push button and its LED, flat (the renders replace it)."""
    b = L.BUTTONS[key]
    x, y, r = b["button"]
    disc(c, x, y, r * 1.22, (0.12, 0.12, 0.12))
    disc(c, x, y, r, (0.05, 0.05, 0.05))
    lx, ly = b["led"]
    if on:
        for i in range(8):
            disc(c, lx, ly, L.LED_R * (2.4 - 0.17 * i), BUTTON_COLOUR, 0.07)
        disc(c, lx, ly, L.LED_R, BUTTON_COLOUR)
    else:
        disc(c, lx, ly, L.LED_R * 1.2, (0.70, 0.70, 0.69))
        disc(c, lx, ly, L.LED_R, (0.88, 0.88, 0.87))


def badge(c, x, y, kind, r=1.15):
    """A small black disc with a white pictogram beside a label (our own drawings): "timbre",
    partials growing brighter; "morph", a circle turning into a square."""
    disc(c, x, y, r, L.INK)
    c.save()
    c.translate(x, y)
    c.scale(r * 0.62, r * 0.62)
    c.set_source_rgb(1, 1, 1)
    c.set_line_width(0.24)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    if kind == "timbre":
        for i, h in enumerate((0.55, 0.95, 1.35)):
            px = -0.6 + 0.6 * i
            c.move_to(px, 0.65)
            c.line_to(px, 0.65 - h)
        c.stroke()
    else:
        c.arc(-0.05, 0.0, 0.7, math.pi / 2, 3 * math.pi / 2)
        c.line_to(0.7, -0.7)
        c.line_to(0.7, 0.7)
        c.close_path()
        c.stroke()
    c.restore()


BADGES = {"TIMBRE": ("timbre", "left"), "MORPH": ("morph", "right")}


# ---------------------------------------------------------------- the panel

def chevron_band(c):
    # the band across the top, printed flat as the module's: two fine rules and between them a
    # frieze of thin chevrons that turn round every few, crossing where they meet point to
    # point and closing into a diamond where they meet back to back (our own drawing)
    c.set_source_rgb(*L.STRIPE)
    c.rectangle(0, 0.75, L.W, 0.22)
    c.rectangle(0, 3.03, L.W, 0.22)
    c.fill()
    c.save()
    c.rectangle(0, 1.2, L.W, 1.6)
    c.clip()
    c.set_line_width(0.2)
    c.set_line_join(cairo.LINE_JOIN_MITER)
    top, bottom, mid = 1.3, 2.7, 2.0
    pitch, depth, run = 0.62, 0.7, 7          # chevron spacing, how far each points, per run
    x0 = 0.4
    i = 0
    while x0 < L.W + 2:
        right = (i // run) % 2 == 0
        for _ in range(run):
            if right:
                c.move_to(x0, top)
                c.line_to(x0 + depth, mid)
                c.line_to(x0, bottom)
            else:
                c.move_to(x0 + depth, top)
                c.line_to(x0, mid)
                c.line_to(x0 + depth, bottom)
            x0 += pitch
            i += 1
        x0 += 0.3                              # a little air at each turn
    c.stroke()
    c.restore()


def logo(c):
    """MACRO 24's wordmark: the name, widely spaced; under it one line that morphs from a sine
    through a rounded wave to a square across its length (a macro oscillator's one knob
    through its models), fading in from the left; 24 MODELS under it."""
    x, y = L.LOGO
    text(c, "MACRO 24", x, y, 2.9, tracking=0.12)
    x0, x1, wy, amp = L.LOGO_WAVE
    c.set_line_width(0.32)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.set_source_rgb(*L.INK)
    n = 360
    cycles = 3.0
    for i in range(n + 1):
        t = i / n
        ph = 2 * math.pi * cycles * t
        sharp = 1.0 + 14.0 * t ** 2                    # sine at the left, nearly square at the right
        wave = math.tanh(sharp * math.sin(ph)) / math.tanh(sharp)
        px, py = x0 + (x1 - x0) * t, wy - amp * wave
        (c.move_to if i == 0 else c.line_to)(px, py)
    c.stroke()
    sx, sy = L.LOGO_SUB
    text(c, "24  MODELS", sx, sy, 1.55, tracking=0.14)


def background(c, printed=False):
    """The panel; printed: only what is printed on it (Blender's texture: no knobs, LEDs, button)."""
    c.set_source_rgb(*L.PANEL)
    c.paint()
    chevron_band(c)     # both skins (Mist first had another hatching)
    # the bar along the bottom
    c.set_source_rgb(*L.STRIPE)
    c.rectangle(2, 51.6, L.W - 4, 0.45)
    c.fill()
    logo(c)

    # model matrix
    for k in range(len(L.MODELS)):
        icon(c, k)
        if not printed:
            led(c, k, False)

    # dotted links: TIMBRE / MORPH down to their envelope amounts, the three amounts to ENVELOPE
    for key, amount in (("TIMBRE", "TIMBRE_AMOUNT"), ("MORPH", "MORPH_AMOUNT")):
        x, _, _ = knob_centre(key)
        dotted(c, [(x, 35.6), (x, 38.2)])
    for key in ("TIMBRE_AMOUNT", "FM_AMOUNT", "MORPH_AMOUNT"):
        x, y, d = knob_centre(key)
        dotted(c, [(x, y + d / 2 + 0.9), (x, 47.5)])
    dotted(c, [(knob_centre("TIMBRE_AMOUNT")[0], 47.5), (knob_centre("MORPH_AMOUNT")[0], 47.5)])
    c.rectangle(66.5, 46.0, 15.0, 3.0)
    c.set_source_rgb(*L.PANEL)
    c.fill()
    text(c, "ENVELOPE", 74, 47.5, 1.9)
    # - and + beside each attenuverter
    for key in ("TIMBRE_AMOUNT", "FM_AMOUNT", "MORPH_AMOUNT"):
        x, y, d = knob_centre(key)
        c.set_source_rgb(*L.INK)
        c.set_line_width(0.3)
        c.move_to(x - d / 2 - 1.4, y - 2.2)     # (v13: closer, following the smaller knobs)
        c.line_to(x - d / 2 - 0.3, y - 2.2)
        c.move_to(x + d / 2 + 0.3, y - 2.2)
        c.line_to(x + d / 2 + 1.4, y - 2.2)
        c.move_to(x + d / 2 + 0.85, y - 2.75)
        c.line_to(x + d / 2 + 0.85, y - 1.65)
        c.stroke()

    # the dark output box
    bx, by, bw, bh = L.OUT_BOX
    r = 1.2
    c.new_sub_path()
    c.arc(bx + bw - r, by + r, r, -math.pi / 2, 0)
    c.arc(bx + bw - r, by + bh - r, r, 0, math.pi / 2)
    c.arc(bx + r, by + bh - r, r, math.pi / 2, math.pi)
    c.arc(bx + r, by + r, r, math.pi, 1.5 * math.pi)
    c.close_path()
    c.set_source_rgb(*L.BOX)
    c.fill()
    white = (0.97, 0.97, 0.96)
    ax, ay, ad = knob_centre("AUX_MIX")
    text(c, "OUT", ax - 4.0, 37.2, 2.3, white)
    text(c, "AUX", ax + 4.0, 37.2, 2.3, white)
    lx, _, _ = knob_centre("LEVEL")
    text(c, "LEVEL", lx, 37.2, 2.3, white)
    gx, _, _ = knob_centre("GLIDE")
    text(c, "GLIDE", gx, 37.2, 2.3, white)

    for key, b in L.BUTTONS.items():     # after the dark box: LEGATO's label is on it
        lx, ly = b["label"]
        if b["on_dark"]:
            text(c, key, lx, ly, 1.9, (0.97, 0.97, 0.96))
        else:
            text(c, key, lx, ly, 2.3)
        if not printed:
            push_button(c, key, False)

    for key, (style, x, y, d, label, at) in L.KNOBS.items():
        if not printed:
            knob_body(c, key)
        if label:
            width = text(c, label, at[0], at[1], 2.6 if d >= 10 else 2.3)
            if key in BADGES:   # as the module: a small pictogram beside TIMBRE and MORPH
                kind, side = BADGES[key]
                offset = width / 2 + 1.9
                badge(c, at[0] - offset if side == "left" else at[0] + offset, at[1], kind)
    if L.SKIN == "mist":     # a dot at each end of every knob's travel
        for key in L.KNOBS:
            x, y, d = knob_centre(key)
            colour = (0.70, 0.74, 0.79) if key in ("AUX_MIX", "GLIDE", "LEVEL") else L.INK
            for deg in (-L.SWEEP / 2, L.SWEEP / 2):
                a = math.radians(deg)
                rr = d * 0.42 + 0.75
                disc(c, x + math.sin(a) * rr, y - math.cos(a) * rr, 0.22, colour)


# ---------------------------------------------------------------- output

def render(draw, cell, opaque=False):
    """Draws (panel coordinates) into the cell; returns a PIL image at SCALE px per unit."""
    x, y, w, h = cell
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, round(w * SCALE), round(h * SCALE))
    c = cairo.Context(surface)
    c.scale(SCALE, SCALE)
    c.translate(-x, -y)
    draw(c)
    surface.flush()
    image = Image.frombuffer("RGBA", (surface.get_width(), surface.get_height()), bytes(surface.get_data()),
                             "raw", "BGRA", 0, 1)
    # cairo's pixels are premultiplied: undo it
    image = image.convert("RGBa").convert("RGBA") if not opaque else image.convert("RGB")
    return image


def svg(image, cell, opaque=False):
    """An SVG exactly the cell's size (Bitwig hangs a larger image from the cell's top-left),
    the image cropped to its visible pixels when transparent."""
    _, _, w, h = cell
    ox = oy = 0
    if not opaque:
        box = image.getchannel("A").getbbox()
        if box is None:
            box = (0, 0, 1, 1)
        image = image.crop(box)
        ox, oy = box[0], box[1]
    buffer = io.BytesIO()
    if opaque:
        image.save(buffer, "JPEG", quality=92)
        mime = "jpeg"
    else:
        image.save(buffer, "PNG", optimize=True)
        mime = "png"
    k = L.PX_PER_UNIT / SCALE
    data = base64.b64encode(buffer.getvalue()).decode()
    return (f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
            f'width="{w * L.PX_PER_UNIT:.2f}" height="{h * L.PX_PER_UNIT:.2f}" '
            f'viewBox="0 0 {w * L.PX_PER_UNIT:.2f} {h * L.PX_PER_UNIT:.2f}">'
            f'<image x="{ox * k:.3f}" y="{oy * k:.3f}" width="{image.width * k:.3f}" height="{image.height * k:.3f}" '
            f'xlink:href="data:image/{mime};base64,{data}"/></svg>')


RENDER = HERE / L.RENDER_DIR


def from_render(name, cell):
    """A Blender render (render_panel.py) of the cell, as a PIL image at SCALE px per unit."""
    image = Image.open(RENDER / f"{name}.png").convert("RGB")
    x, y, w, h = cell
    assert image.size == (round(w * SCALE), round(h * SCALE)), (name, image.size, cell)
    return image


def glow(image, cell, centre, colour, radius=1.95):
    """A lit LED's light over its render: its colour mixed over the panel round it (a screen
    or added glow washes out to white on the pale panel), strongest on the dome, fading out
    within radius (grid units), inside the cell, with a small pale hot spot."""
    import numpy as np
    x, y, w, h = cell
    cx, cy = centre
    yy, xx = np.mgrid[0:image.height, 0:image.width]
    d = np.hypot((xx + 0.5) / SCALE + x - cx, (yy + 0.5) / SCALE + y - cy) / radius
    halo = np.clip(1.0 - d, 0.0, 1.0) ** 1.8 * 0.75
    dome = np.clip(1.0 - d / 0.5, 0.0, 1.0) ** 0.6 * 0.55        # the lit dome itself
    core = np.clip(1.0 - d / 0.22, 0.0, 1.0) ** 1.5 * 0.35       # the hot spot
    rgb = np.asarray(image.convert("RGB"), dtype=np.float32) / 255.0
    col = np.array(colour, dtype=np.float32)
    a = np.clip(halo + dome, 0.0, 1.0)[..., None]
    out = rgb * (1.0 - a) + col * a
    out = out + (1.0 - out) * core[..., None]
    return Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB")


BUTTON_COLOUR = (1.0, 0.78, 0.35)   # the push buttons' LEDs: amber


def pieces(rendered):
    """(name, cell, image function, opaque) of every piece; rendered: the 3D look (render/)."""
    full = (0, 0, L.W, L.H)
    if rendered:
        yield "bg", full, lambda: from_render("bg", full), True
    else:
        yield "bg", full, lambda: render(background, full, True), True
    for key in L.KNOBS:
        cell = L.knob_cell(key)
        for k in range(L.pointers(key)):
            if rendered:
                yield f"ptr_{key}_{k}", cell, (lambda key=key, k=k, cell=cell: from_render(f"knob_{key}_{k}", cell)), True
            else:
                yield f"ptr_{key}_{k}", cell, (lambda key=key, k=k, cell=cell: render(
                    lambda c: knob_pointer(c, key, k), cell)), False
    cx = L.NAME_CELL[0] + L.NAME_CELL[2] / 2
    cy = L.NAME_CELL[1] + L.NAME_CELL[3] / 2
    for k in range(len(L.MODELS)):
        cell = L.led_cell(k)
        if rendered:
            yield f"led_{k}", cell, (lambda k=k, cell=cell: glow(from_render(f"led_{k}", cell), cell,
                                                                  L.model_led_centre(k), L.BANK[k // 8])), True
        else:
            yield f"led_{k}", cell, (lambda k=k, cell=cell: render(lambda c: led(c, k, True), cell)), False
        yield f"name_{k}", L.NAME_CELL, (lambda k=k: render(
            lambda c: text(c, L.MODELS[k].upper(), cx, cy, 2.6, L.BANK[k // 8]), L.NAME_CELL)), False
        # the hover areas: empty, transparent
        yield f"tip_{k}", L.tip_cell(k), (lambda k=k: render(lambda c: None, L.tip_cell(k))), False
    for key, b in L.BUTTONS.items():
        cell, name = b["art"], key.lower()
        for state in (0, 1):
            if rendered:
                yield f"{name}_{state}", cell, (lambda state=state, cell=cell, name=name, b=b: glow(
                    from_render(f"{name}_{state}", cell), cell, b["led"], BUTTON_COLOUR)
                    if state else from_render(f"{name}_{state}", cell)), True
            else:
                yield f"{name}_{state}", cell, (lambda state=state, cell=cell, key=key: render(
                    lambda c: (background(c), push_button(c, key, state == 1)), cell, True)), True


def print_layer(path):
    """The printed panel for Blender's texture, at layout.PRINT_SCALE px per unit."""
    global SCALE
    keep, SCALE = SCALE, float(L.PRINT_SCALE)
    image = render(lambda c: background(c, printed=True), (0, 0, L.W, L.H), True)
    SCALE = keep
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path)
    print(path)


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("--print", dest="print_png", type=Path, nargs="?", const=RENDER / "print.png",
                     help="write the printed layer for render_panel.py and stop")
    cli.add_argument("--flat", action="store_true", help="the flat cairo art even if render/ exists")
    cli.add_argument("--preview", type=Path, help="also write the panel as shown at --model, knobs at 12 o'clock")
    cli.add_argument("--model", type=int, default=8)
    cli.add_argument("--legato", type=int, choices=(0, 1), default=0, help="the preview's LEGATO state")
    args = cli.parse_args()
    if args.print_png:
        print_layer(args.print_png)
        return
    rendered = not args.flat and (RENDER / "bg.png").exists()
    OUT.mkdir(exist_ok=True)
    for old in OUT.glob("*.svg"):
        old.unlink()
    cells = {}
    images = {}
    total = 0
    for name, cell, make, opaque in pieces(rendered):
        image = make()
        text_svg = svg(image, cell, opaque)
        (OUT / f"{name}.svg").write_text(text_svg, encoding="utf-8")
        cells[name] = list(cell)
        images[name] = image
        total += len(text_svg)
    (OUT / "cells.json").write_text(json.dumps(cells, indent=0), encoding="utf-8")
    print(f"{len(cells)} pieces ({'rendered' if rendered else 'flat'}), {total / 1e6:.2f} MB of SVG")
    if args.preview:
        panel = images["bg"].convert("RGBA")

        def put(name):
            x, y = cells[name][:2]
            im = images[name].convert("RGBA")
            panel.alpha_composite(im, (round(x * SCALE), round(y * SCALE)))

        for key in L.KNOBS:
            m = L.pointers(key)
            put(f"ptr_{key}_{args.model if key == 'MODEL' else (m - 1) // 2}")
        put(f"led_{args.model}")
        put(f"name_{args.model}")
        put("sustain_1")
        put(f"legato_{args.legato}")
        panel.convert("RGB").save(args.preview)
        print(args.preview)


if __name__ == "__main__":
    main()
