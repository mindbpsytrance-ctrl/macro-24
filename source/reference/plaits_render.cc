// Reference renderer: runs Mutable Instruments' original Plaits DSP (MIT, Emilie Gillet)
// on the desktop and writes a 32-bit float WAV, so a Nitro port can be compared
// sample by sample against the original.
//
// Two modes:
//   --mode engine : one engine's raw float output (out = L, aux = R), before the
//                   voice's LPG / limiter / int16 stage. Best for porting an engine.
//   --mode voice  : the whole Plaits voice (engine selection, envelopes, LPG,
//                   post-processing), as the hardware outputs it (int16 / 32768).
//
// usage: plaits_render [options] out.wav
//   --mode engine|voice   (engine)
//   --engine N            0..23, the order of Voice::Init (see --list)
//   --note F              MIDI note, may be fractional (48)
//   --harmonics F --timbre F --morph F   0..1 (0.5)
//   --accent F            engine mode: 0..1 (0.8)
//   --seconds F           (2)
//   --trigger-every F     seconds between triggers, 0 = never triggered (0)
//   --gate F              seconds the trigger stays high (0.01)
//   --decay F --lpg F     voice mode: decay and LPG colour, 0..1 (0.5 0.5)
//   --level-gate          voice mode: LEVEL patched too, with the trigger's gate (Macro 24's Sustain)
//   --block N             samples per Render call, 1..24 (24)
//   --list                print the engine indices and exit

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "plaits/dsp/dsp.h"
#include "plaits/dsp/voice.h"
#include "plaits/resources.h"

using namespace plaits;

static const char* kEngineNames[kMaxEngines] = {
  "virtual_analog_vcf", "phase_distortion", "six_op_a", "six_op_b", "six_op_c",
  "wave_terrain", "string_machine", "chiptune",
  "virtual_analog", "waveshaping", "fm", "grain", "additive", "wavetable", "chord", "speech",
  "swarm", "noise", "particle", "string", "modal", "bass_drum", "snare_drum", "hi_hat",
};

static void WriteWav(const char* path, const std::vector<float>& interleaved, int channels, int rate) {
  FILE* f = fopen(path, "wb");
  if (!f) { perror(path); exit(1); }
  uint32_t data_bytes = interleaved.size() * 4;
  auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
  auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
  fwrite("RIFF", 1, 4, f); u32(36 + data_bytes); fwrite("WAVE", 1, 4, f);
  fwrite("fmt ", 1, 4, f); u32(16); u16(3); u16(channels); u32(rate);
  u32(rate * channels * 4); u16(channels * 4); u16(32);
  fwrite("data", 1, 4, f); u32(data_bytes);
  fwrite(interleaved.data(), 4, interleaved.size(), f);
  fclose(f);
}

// The engines, registered as in Voice::Init (Voice keeps them private).
struct Engines {
  VirtualAnalogVCFEngine vavcf; PhaseDistortionEngine pd; SixOpEngine six; WaveTerrainEngine terrain;
  StringMachineEngine strmach; ChiptuneEngine chip;
  VirtualAnalogEngine va; WaveshapingEngine ws; FMEngine fm; GrainEngine grain; AdditiveEngine add;
  WavetableEngine wt; ChordEngine chord; SpeechEngine speech;
  SwarmEngine swarm; NoiseEngine noise; ParticleEngine particle; StringEngine string; ModalEngine modal;
  BassDrumEngine bd; SnareDrumEngine sd; HiHatEngine hh;
  Engine* get(int i) {
    Engine* table[kMaxEngines] = { &vavcf, &pd, &six, &six, &six, &terrain, &strmach, &chip,
      &va, &ws, &fm, &grain, &add, &wt, &chord, &speech,
      &swarm, &noise, &particle, &string, &modal, &bd, &sd, &hh };
    return table[i];
  }
};

static char ram[32768];

int main(int argc, char** argv) {
  std::string mode = "engine";
  int engine = 8, block = 24;
  float note = 48.0f, harmonics = 0.5f, timbre = 0.5f, morph = 0.5f, accent = 0.8f;
  float seconds = 2.0f, trigger_every = 0.0f, gate = 0.01f, decay = 0.5f, lpg = 0.5f;
  bool level_gate = false;
  const char* out_path = nullptr;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto next = [&]() -> const char* { if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); exit(2); } return argv[++i]; };
    if (a == "--list") { for (int e = 0; e < kMaxEngines; ++e) printf("%2d %s\n", e, kEngineNames[e]); return 0; }
    else if (a == "--mode") mode = next();
    else if (a == "--engine") engine = atoi(next());
    else if (a == "--note") note = atof(next());
    else if (a == "--harmonics") harmonics = atof(next());
    else if (a == "--timbre") timbre = atof(next());
    else if (a == "--morph") morph = atof(next());
    else if (a == "--accent") accent = atof(next());
    else if (a == "--seconds") seconds = atof(next());
    else if (a == "--trigger-every") trigger_every = atof(next());
    else if (a == "--gate") gate = atof(next());
    else if (a == "--level-gate") level_gate = true;
    else if (a == "--decay") decay = atof(next());
    else if (a == "--lpg") lpg = atof(next());
    else if (a == "--block") block = atoi(next());
    else if (a[0] == '-') { fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    else out_path = argv[i];
  }
  if (!out_path || engine < 0 || engine >= kMaxEngines || block < 1 || block > (int)kMaxBlockSize) {
    fprintf(stderr, "usage: plaits_render [--mode engine|voice] [--engine 0..23] ... out.wav (--list for engines)\n");
    return 2;
  }

  const size_t total = (size_t)(seconds * kSampleRate);
  const size_t every = (size_t)(trigger_every * kSampleRate);
  const size_t gate_len = std::max<size_t>(1, (size_t)(gate * kSampleRate));
  std::vector<float> wav;
  wav.reserve(total * 2);

  if (mode == "engine") {
    static Engines engines;
    stmlib::BufferAllocator allocator(ram, sizeof(ram));
    Engine* e = engines.get(engine);
    e->Init(&allocator);
    // As Voice::Render does on an engine change (no user data; the six-op engines get their factory banks).
    e->LoadUserData(engine >= 2 && engine <= 4 ? fm_patches_table[engine - 2] : nullptr);
    e->Reset();
    EngineParameters p;
    p.note = note; p.harmonics = harmonics; p.timbre = timbre; p.morph = morph; p.accent = accent;
    bool high = false;
    for (size_t i = 0; i < total; i += block) {
      size_t n = std::min<size_t>(block, total - i);
      // The trigger is evaluated once per block, as on the module.
      bool now = every && (i % every) < gate_len;
      // As Voice::Render builds it: rising edge and high are separate bits.
      p.trigger = every ? ((now && !high ? TRIGGER_RISING_EDGE : TRIGGER_LOW) | (now ? TRIGGER_HIGH : TRIGGER_LOW))
                        : TRIGGER_UNPATCHED;
      high = now;
      float out[kMaxBlockSize], aux[kMaxBlockSize];
      bool already_enveloped = false;
      e->Render(p, out, aux, n, &already_enveloped);
      for (size_t j = 0; j < n; ++j) { wav.push_back(out[j]); wav.push_back(aux[j]); }
    }
  } else if (mode == "voice") {
    static Voice voice;
    stmlib::BufferAllocator allocator(ram, sizeof(ram));
    voice.Init(&allocator);
    Patch patch = {};
    patch.note = note; patch.harmonics = harmonics; patch.timbre = timbre; patch.morph = morph;
    patch.engine = engine; patch.decay = decay; patch.lpg_colour = lpg;
    Modulations mod = {};
    mod.trigger_patched = every != 0;
    mod.level_patched = level_gate;
    for (size_t i = 0; i < total; i += block) {
      size_t n = std::min<size_t>(block, total - i);
      mod.trigger = (every && (i % every) < gate_len) ? 1.0f : 0.0f;
      if (level_gate) mod.level = mod.trigger;
      Voice::Frame frames[kMaxBlockSize];
      voice.Render(patch, mod, frames, n);
      for (size_t j = 0; j < n; ++j) {
        wav.push_back(frames[j].out / 32768.0f);
        wav.push_back(frames[j].aux / 32768.0f);
      }
    }
  } else {
    fprintf(stderr, "unknown mode %s\n", mode.c_str());
    return 2;
  }
  WriteWav(out_path, wav, 2, (int)kSampleRate);
  fprintf(stderr, "%s: %s engine %d (%s), %zu frames\n", out_path, mode.c_str(), engine, kEngineNames[engine], wav.size() / 2);
  return 0;
}
