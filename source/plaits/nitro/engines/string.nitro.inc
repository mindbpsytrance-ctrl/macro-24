// plaits/dsp/engine/string_engine.cc, physical_modelling/string_voice.cc (Emilie Gillet, MIT):
// three alternating Karplus-Strong strings. OUT = strings, AUX = excitation.
// String voice k uses SVF k (excitation) and 3 + k (damping).

@INCLUDE ../lib/string_model.nitro.inc@

    f32[3] se_f0;
    f32[16] se_f0_line;     // DelayLine<float, 16>
    i32 se_f0_wp = 0;
    i32 se_active_string = 2;
    i32[3] sv_remaining_noise_samples;

    void string_init()
    {
        for (i32 i = 0; (i < 3); ++i)
        {
            svf_init(i);
            st_init(i);
            sv_remaining_noise_samples[i] = 0;
            se_f0[i] = 0.01;
        }
        se_active_string = 2;
        for (i32 i = 0; (i < 16); ++i) se_f0_line[i] = 0.0;
        se_f0_wp = 0;
    }

    void string_reset()
    {
        for (i32 i = 0; (i < 16); ++i) se_f0_line[i] = 0.0;
        se_f0_wp = 0;
        for (i32 i = 0; (i < 3); ++i) st_reset(i);
    }

    f32 dust(f32 frequency)
    {
        f32 inv_frequency = 1.0 / frequency;
        f32 u = rng_float();
        if (u < frequency) return u * inv_frequency;
        return 0.0;
    }

    void sv_render(i32 k, bool sustain, bool trigger, f32 accent, f32 f0, f32 structure,
                   f32 brightness_in, f32 damping_in, i32 size)
    {
        f32 brightness = brightness_in;
        f32 damping = damping_in;
        f32 density = brightness * brightness;
        brightness = brightness + 0.25 * accent * (1.0 - brightness);
        damping = damping + 0.25 * accent * (1.0 - damping);

        if (trigger || sustain)
        {
            f32 kRange = 72.0;
            f32 f = 4.0 * f0;
            f32 cutoff = fmin(f * semitones_to_ratio((brightness * (2.0 - brightness) - 0.5) * kRange), 0.499);
            f32 q = sustain ? 1.0 : 0.5;
            sv_remaining_noise_samples[k] = cast(1.0 / f0, i32);
            svf_set_g_q(k, tan_dirty(cutoff), q);
        }

        if (sustain)
        {
            f32 dust_f = 0.00005 + 0.99995 * density * density;
            for (i32 i = 0; (i < size); ++i) temp[i] = dust(dust_f) * (8.0 - dust_f * 6.0) * accent;
        }
        else if (sv_remaining_noise_samples[k] != 0)
        {
            i32 noise_samples = sv_remaining_noise_samples[k] < size ? sv_remaining_noise_samples[k] : size;
            sv_remaining_noise_samples[k] = sv_remaining_noise_samples[k] - noise_samples;
            for (i32 i = 0; (i < size); ++i)
            {
                temp[i] = i < noise_samples ? 2.0 * rng_float() - 1.0 : 0.0;
            }
        }
        else
        {
            for (i32 i = 0; (i < size); ++i) temp[i] = 0.0;
        }

        for (i32 i = 0; (i < size); ++i)
        {
            svf_tick(k, temp[i]);
            temp[i] = svf_lp;
            abuf[i] = abuf[i] + temp[i];
        }

        f32 non_linearity = structure < 0.24
            ? (structure - 0.24) * 4.166
            : (structure > 0.26 ? (structure - 0.26) * 1.35135 : 0.0);
        st_process(k, f0, non_linearity, brightness, damping, size);
    }

    void string_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        bool rising = (p_trigger & 1) != 0;
        bool unpatched = (p_trigger & 2) != 0;
        if (rising)
        {
            // f0_delay_.Read(14)
            se_f0[se_active_string] = se_f0_line[(se_f0_wp + 14) & 15];
            se_active_string = (se_active_string + 1) % 3;
        }
        f32 f0 = note_to_frequency(p_note);
        se_f0[se_active_string] = f0;
        se_f0_line[se_f0_wp] = f0;
        se_f0_wp = (se_f0_wp - 1 + 16) & 15;

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.0;
            abuf[i] = 0.0;
        }
        for (i32 k = 0; (k < 3); ++k)
        {
            sv_render(k, unpatched && k == se_active_string, rising && k == se_active_string,
                      p_accent, se_f0[k], p_harmonics, p_timbre * p_timbre, p_morph, size);
        }
    }
