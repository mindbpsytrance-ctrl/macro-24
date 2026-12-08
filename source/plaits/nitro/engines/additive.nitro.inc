// plaits/dsp/engine/additive_engine.cc (Emilie Gillet, MIT): 24 integer harmonics on OUT,
// 8 organ (Hammond-like) harmonics on AUX.

@INCLUDE ../lib/harmonic_oscillator.nitro.inc@

    f32[36] add_amplitudes;
    i32[8] add_organ_harmonics;

    void additive_init()
    {
        add_organ_harmonics = [0, 1, 2, 3, 5, 7, 9, 11];
        for (i32 k = 0; (k < 3); ++k) ho_init(k);
    }

    void additive_reset()
    {
        for (i32 i = 0; (i < 36); ++i) add_amplitudes[i] = 0.0;
    }

    void add_update_amplitudes(f32 centroid, f32 slope, f32 bumps, i32 offset, bool organ, i32 num_harmonics)
    {
        f32 n = cast(num_harmonics, f32) - 1.0;
        f32 margin = (1.0 / slope - 1.0) / (1.0 + bumps);
        f32 center = centroid * (n + margin) - 0.5 * margin;
        f32 sum = 0.001;
        for (i32 i = 0; (i < num_harmonics); ++i)
        {
            f32 order = fabs(cast(i, f32) - center) * slope;
            f32 gain = 1.0 - order;
            gain = gain + fabs(gain);
            gain = gain * gain;
            f32 b = 0.25 + order * bumps;
            f32 bump_factor = 1.0 + sine(b);
            gain = gain * bump_factor;
            gain = gain * gain;
            gain = gain * gain;
            i32 j = offset + (organ ? add_organ_harmonics[i] : i);
            add_amplitudes[j] = add_amplitudes[j] + 0.001 * (gain - add_amplitudes[j]);
            sum = sum + add_amplitudes[j];
        }
        sum = 1.0 / sum;
        for (i32 i = 0; (i < num_harmonics); ++i)
        {
            i32 j = offset + (organ ? add_organ_harmonics[i] : i);
            add_amplitudes[j] = add_amplitudes[j] * sum;
        }
    }

    void additive_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 centroid = p_timbre;
        f32 raw_bumps = p_harmonics;
        f32 raw_slope = (1.0 - 0.6 * raw_bumps) * p_morph;
        f32 slope = 0.01 + 1.99 * raw_slope * raw_slope * raw_slope;
        f32 bumps = 16.0 * raw_bumps * raw_bumps;

        add_update_amplitudes(centroid, slope, bumps, 0, false, 24);
        for (i32 i = 0; (i < 36); ++i) ho_amplitudes[i] = add_amplitudes[i];
        ho_render(0, 1, f0, 0, false, size);
        ho_render(1, 13, f0, 12, true, size);
        for (i32 i = 0; (i < size); ++i) obuf[i] = osc[i];

        add_update_amplitudes(centroid, slope, bumps, 24, true, 8);
        for (i32 i = 24; (i < 36); ++i) ho_amplitudes[i] = add_amplitudes[i];
        ho_render(2, 1, f0, 24, false, size);
        for (i32 i = 0; (i < size); ++i) abuf[i] = osc[i];
    }
