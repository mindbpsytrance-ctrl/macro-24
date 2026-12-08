"""Decodes Plaits' LPC10 word banks (plaits/dsp/speech/lpc_speech_synth_words.cc, bitstreams
from TI ROMs) and the controller's phoneme frames into nitro/lib/lpc_words.nitro.inc.

The decoder is LPCSpeechSynthWordBank::LoadNextWord, run here once instead of on the device:
a frame keeps the previous frame's values for the fields its bits leave out (repeat frames,
unvoiced frames' k4..k9, silent frames), as upstream does. Frames are packed four i32 per
frame; lpc_frames holds the five banks one after the other, then the 15 phonemes, then a
zero guard frame (PlayFrame reads frame + 1 even when it blends with weight 0).

usage: python3 -I gen_lpc_words.py
"""
from __future__ import annotations

import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
SPEECH = HERE.parent / "upstream/eurorack/plaits/dsp/speech"
OUT = HERE / "nitro/lib/lpc_words.nitro.inc"
MAX_WORDS = 32


def ints(body: str) -> list[int]:
    body = re.sub(r"//[^\n]*", "", body)
    return [int(x, 0) for x in re.findall(r"-?0x[0-9a-fA-F]+|-?\d+", body)]


def luts(text: str) -> dict[str, list[int]]:
    return {m.group(1): ints(m.group(2))
            for m in re.finditer(r"LPCSpeechSynthWordBank::(\w+_lut_)\[\d+\] = \{(.*?)\};", text, re.S)}


def reverse(b: int) -> int:
    b = ((b >> 4) | (b << 4)) & 0xFF
    b = (((b & 0xCC) >> 2) | ((b & 0x33) << 2)) & 0xFF
    return (((b & 0xAA) >> 1) | ((b & 0x55) << 1)) & 0xFF


class BitStream:
    def __init__(self, data: list[int], p: int):
        self.data, self.p, self.available, self.bits = data, p, 0, 0

    def get(self, n: int) -> int:
        shift = n
        if n > self.available:
            self.bits = (self.bits << self.available) & 0xFFFF
            shift -= self.available
            self.bits |= reverse(self.data[self.p])
            self.p += 1
            self.available += 8
        self.bits = (self.bits << shift) & 0xFFFF
        result = (self.bits >> 8) & 0xFF
        self.bits &= 0xFF
        self.available -= n
        return result

    def flush(self):
        while self.available:
            self.get(1)


FIELDS = ("energy", "period", "k0", "k1", "k2", "k3", "k4", "k5", "k6", "k7", "k8", "k9")


def decode_bank(data: list[int], lut: dict[str, list[int]]):
    frames, boundaries, p = [], [], 0
    while p < len(data):
        boundaries.append(len(frames))
        bs = BitStream(data, p)
        f = dict.fromkeys(FIELDS, 0)
        while True:
            energy = bs.get(4)
            if energy == 0:
                f["energy"] = 0
            elif energy == 0xF:
                bs.flush()
                break
            else:
                f["energy"] = lut["energy_lut_"][energy]
                repeat = bs.get(1)
                f["period"] = lut["period_lut_"][bs.get(6)]
                if not repeat:
                    for k, bits in (("k0", 5), ("k1", 5), ("k2", 4), ("k3", 4)):
                        f[k] = lut[k + "_lut_"][bs.get(bits)]
                    if f["period"]:
                        for k, bits in (("k4", 4), ("k5", 4), ("k6", 4), ("k7", 3), ("k8", 3), ("k9", 3)):
                            f[k] = lut[k + "_lut_"][bs.get(bits)]
            frames.append(tuple(f[k] for k in FIELDS))
        p = bs.p
    boundaries.append(len(frames))
    assert len(boundaries) <= MAX_WORDS + 1 and len(frames) <= 1024
    return frames, boundaries


def pack(fr) -> list[int]:
    e, per, k0, k1, k2, k3, k4, k5, k6, k7, k8, k9 = fr
    u8 = lambda v: v & 0xFF
    u16 = lambda v: v & 0xFFFF
    s32 = lambda v: v - (1 << 32) if v >= 1 << 31 else v
    # Fields are read back with a shift, a mask and a sign fix (lpc_field), never relying on
    # the sign of a shift: bit 31 is only ever part of the top byte.
    return [s32(e | per << 8 | u16(k0) << 16), s32(u16(k1) | u8(k2) << 16 | u8(k3) << 24),
            s32(u8(k4) | u8(k5) << 8 | u8(k6) << 16 | u8(k7) << 24), s32(u8(k8) | u8(k9) << 8)]


def main():
    ctl = (SPEECH / "lpc_speech_synth_controller.cc").read_text()
    lut = luts(ctl)
    words = (SPEECH / "lpc_speech_synth_words.cc").read_text()
    banks = [ints(m.group(1)) for m in re.finditer(r"const uint8_t bank_\d\[\] = \{(.*?)\};", words, re.S)]
    phon_text = (SPEECH / "lpc_speech_synth_phonemes.cc").read_text()
    phon_body = phon_text.split("phonemes_[kLPCSpeechSynthNumPhonemes] = {", 1)[1].rsplit("};", 1)[0]
    phon_vals = ints(phon_body)
    assert len(phon_vals) == 15 * 12
    phonemes = [tuple(phon_vals[i * 12:(i + 1) * 12]) for i in range(15)]

    all_frames, offsets, counts, nwords, bounds = [], [], [], [], []
    for data in banks:
        frames, b = decode_bank(data, lut)
        offsets.append(len(all_frames))
        counts.append(len(frames))
        nwords.append(len(b) - 1)
        bounds += b + [0] * (MAX_WORDS + 1 - len(b))
        all_frames += frames
    phoneme_offset = len(all_frames)
    all_frames += phonemes + [(0,) * 12]
    packed = [w for fr in all_frames for w in pack(fr)]

    def arr(vals):
        return ", ".join(str(v) for v in vals)

    OUT.write_text(f"""// Generated by plaits/gen_lpc_words.py from plaits/dsp/speech/lpc_speech_synth_words.cc,
// lpc_speech_synth_controller.cc and lpc_speech_synth_phonemes.cc (Emilie Gillet, MIT; LPC10
// words from TI ROMs). Do not edit. {len(banks)} banks ({arr(counts)} frames), then the
// phonemes at frame {phoneme_offset}, then a zero guard frame. Four i32 per frame.

    const i32 kLpcNumBanks = {len(banks)};
    const i32 kLpcPhonemeOffset = {phoneme_offset};
    i32[{len(packed)}] lpc_frames;
    i32[{len(banks)}] lpc_bank_offset;
    i32[{len(banks)}] lpc_bank_frames;
    i32[{len(banks)}] lpc_bank_words;
    i32[{len(bounds)}] lpc_word_boundaries;   // bank * {MAX_WORDS + 1} + word

    void lpc_words_fill()
    {{
        lpc_frames = [{arr(packed)}];
        lpc_bank_offset = [{arr(offsets)}];
        lpc_bank_frames = [{arr(counts)}];
        lpc_bank_words = [{arr(nwords)}];
        lpc_word_boundaries = [{arr(bounds)}];
    }}
""")
    print(f"{OUT}: {len(all_frames)} frames, words {nwords}")


if __name__ == "__main__":
    main()
