// Shared by the Plaits engine ports: tuning, block buffers, stmlib helpers.

    // NoteToFrequency's base: (440 / 8) / sample rate. @A0_COMMENT@
    const f32 a0 = @A0@;
    // plaits/dsp/dsp.h kSampleRate, for coefficients given in Hz or seconds. A function, not a
    // const: Nitro's front end folds constant expressions with the literals' double values
    // (0.1e-3 * 48000 -> 4.8000002 instead of C++'s float 4.7999997); a call keeps it f32.
    f32 sample_rate() { return @SR@; }
    f32 corrected_sample_rate() { return @CSR@; }   // kCorrectedSampleRate
    const f32 kMaxFrequency = 0.25;
    const f32 kMinFrequency = 0.000001;
    // Block rendering.
    i32 block_size = @BLOCK@;
    i32 pos = 0;
    f32[24] obuf;
    f32[24] abuf;
    f32[24] temp;
    f32[24] osc;
    // ---- stmlib ----

    f32 constrain(f32 v, f32 lo, f32 hi)
    {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    f32 semitones_to_ratio(f32 semitones)
    {
        f32 pitch = semitones + 128.0;
        i32 pitch_integral = cast(pitch, i32);
        f32 pitch_fractional = pitch - cast(pitch_integral, f32);
        return lut_pitch_ratio_high[pitch_integral] * lut_pitch_ratio_low[cast(pitch_fractional * 256.0, i32)];
    }

    f32 this_blep(f32 t) { return 0.5 * t * t; }
    f32 next_blep(f32 t) { f32 u = 1.0 - t; return -0.5 * u * u; }
    f32 next_integrated_blep(f32 t)
    {
        f32 t1 = 0.5 * t;
        f32 t2 = t1 * t1;
        f32 t4 = t2 * t2;
        return 0.1875 - t1 + 1.5 * t2 - t4;
    }
    f32 this_integrated_blep(f32 t) { return next_integrated_blep(1.0 - t); }

    // ---- plaits/dsp/engine/engine.h ----

    f32 note_to_frequency(f32 midi_note)
    {
        f32 n = constrain(midi_note - 9.0, -128.0, 127.0);
        return a0 * 0.25 * semitones_to_ratio(n);
    }

    // ---- plaits/dsp/oscillator/sine_oscillator.h ----

    // Sine(phase): InterpolateWrap(lut_sine, phase, 512).
    f32 sine(f32 phase)
    {
        f32 index = phase - cast(cast(phase, i32), f32);
        index = index * 512.0;
        i32 index_integral = cast(index, i32);
        f32 index_fractional = index - cast(index_integral, f32);
        f32 a = lut_sine[index_integral];
        f32 b = lut_sine[index_integral + 1];
        return a + (b - a) * index_fractional;
    }

    // SineNoWrap(phase): Interpolate(lut_sine, phase, 512) (phase < 1.25).
    f32 sine_no_wrap(f32 phase)
    {
        f32 index = phase * 512.0;
        i32 index_integral = cast(index, i32);
        f32 index_fractional = index - cast(index_integral, f32);
        f32 a = lut_sine[index_integral];
        f32 b = lut_sine[index_integral + 1];
        return a + (b - a) * index_fractional;
    }

    // SinePM(uint32 phase, pm): phase modulation up to an index of 32, on wrapping u32 phase.
    // Nitro compiles >> on u32 to an arithmetic shift: mask after shifting right.
    // SineRaw: lut_sine[phase >> 23], no interpolation.
    f32 sine_raw(u32 phase) { return lut_sine[cast((phase >> 23) & cast(511, u32), i32)]; }

    f32 sine_pm(u32 phase_in, f32 pm)
    {
        u32 phase = phase_in + cast((pm + 32.0) * 67108864.0, u32) * cast(64, u32);
        i32 integral = cast((phase >> 23) & cast(511, u32), i32);
        f32 fractional = cast(phase << 9, f32) / 4294967296.0;
        f32 a = lut_sine[integral];
        f32 b = lut_sine[integral + 1];
        return a + (b - a) * fractional;
    }

    // ---- stmlib/utils/random.h: one LCG shared by everything (Random::rng_state_ = 0x21) ----
    u32 rng_state = 0;
    void rng_init() { rng_state = cast(33, u32); }
    u32 rng_word()
    {
        rng_state = rng_state * cast(1664525, u32) + cast(1013904223, u32);
        return rng_state;
    }
    f32 rng_float() { return cast(rng_word(), f32) / 4294967296.0; }

    // ---- stmlib/dsp/rsqrt.h ----
    f32 fast_rsqrt_carmack(f32 x)
    {
        u32 i = bitcast(x, u32);
        i = cast(1597463007, u32) - ((i >> 1) & cast(2147483647, u32));
        f32 y = bitcast(i, f32);
        f32 x2 = x * 0.5;
        return y * (1.5 - (x2 * y * y));
    }

    f32 soft_limit(f32 x) { return x * (27.0 + x * x) / (27.0 + 9.0 * x * x); }
    f32 soft_clip(f32 x)
    {
        if (x < -3.0) return -1.0;
        if (x > 3.0) return 1.0;
        return soft_limit(x);
    }
