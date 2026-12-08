// plaits/dsp/engine2/phase_distortion_engine.cc (Emilie Gillet, MIT): a sine read through a
// variable-shape phasor, 2x oversampled. OUT = synced shaper, AUX = free-running.
// Oscillator 0 = shaper_ (synced), 1 = modulator_. Needs 2 * size <= 24.

@INCLUDE ../lib/variable_shape_oscillator.nitro.inc@

    void pd_init()
    {
        vs_init(1);
        vs_init(0);
    }

    void pd_reset() { }

    void pd_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = 0.5 * note_to_frequency(p_note);
        f32 r_index = p_harmonics * 128.0;
        i32 r_integral = cast(r_index, i32);
        f32 r_fractional = r_index - cast(r_integral, f32);
        f32 ra = lut_fm_frequency_quantizer[r_integral];
        f32 rb = lut_fm_frequency_quantizer[r_integral + 1];
        f32 modulator_f = fmin(0.25, f0 * semitones_to_ratio(ra + (rb - ra) * r_fractional));
        f32 pw = 0.5 + p_morph * 0.49;
        f32 amount = 8.0 * p_timbre * p_timbre * (1.0 - modulator_f * 3.8);

        vs_render_full(0, true, true, f0, modulator_f, pw, 0.0, amount, 2 * size);
        for (i32 i = 0; (i < 2 * size); ++i) temp[i] = osc[i];
        vs_render_full(1, false, true, f0, modulator_f, pw, 0.0, amount, 2 * size);

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.5 * sine(temp[2 * i] + 0.25);
            obuf[i] = obuf[i] + 0.5 * sine(temp[2 * i + 1] + 0.25);
            abuf[i] = 0.5 * sine(osc[2 * i] + 0.25);
            abuf[i] = abuf[i] + 0.5 * sine(osc[2 * i + 1] + 0.25);
        }
    }
