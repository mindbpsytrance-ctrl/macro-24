// plaits/dsp/engine2/string_machine_engine.cc (Emilie Gillet, MIT): four divide-down voices
// playing a chord, two naive SVFs, ensemble chorus. OUT / AUX = left / right.

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/chord_bank.nitro.inc@
@INCLUDE ../lib/string_synth_oscillator.nitro.inc@
@INCLUDE ../lib/ensemble.nitro.inc@

    f32 sm_morph_lp = 0.0;
    f32 sm_timbre_lp = 0.0;
    f32[66] sm_registrations;

    void strmach_init()
    {
        for (i32 i = 0; (i < 4); ++i) ss_init(i);
        cb_init();
        sm_morph_lp = 0.0;
        sm_timbre_lp = 0.0;
        nsvf_init(0);
        nsvf_init(1);
        ens_init();
        sm_registrations = [1.0, 0.0, 0.0, 0.0, 0.0, 0.0,
                            0.5, 0.0, 0.5, 0.0, 0.0, 0.0,
                            0.4, 0.0, 0.2, 0.0, 0.4, 0.0,
                            0.3, 0.0, 0.0, 0.3, 0.0, 0.4,
                            0.3, 0.0, 0.0, 0.0, 0.0, 0.7,
                            0.2, 0.0, 0.0, 0.2, 0.0, 0.6,
                            0.0, 0.2, 0.1, 0.0, 0.2, 0.5,
                            0.0, 0.3, 0.0, 0.3, 0.0, 0.4,
                            0.0, 0.4, 0.0, 0.3, 0.0, 0.3,
                            0.0, 0.5, 0.0, 0.5, 0.0, 0.0,
                            0.0, 1.0, 0.0, 0.0, 0.0, 0.0];
    }

    void strmach_reset()
    {
        cb_reset();
        ens_reset();
    }

    void strmach_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        sm_morph_lp = sm_morph_lp + 0.1 * (p_morph - sm_morph_lp);
        sm_timbre_lp = sm_timbre_lp + 0.1 * (p_timbre - sm_timbre_lp);
        cb_set_chord(p_harmonics);

        f32 registration = fmax(sm_morph_lp, 0.0) * (11.0 - 1.001);
        i32 registration_integral = cast(registration, i32);
        f32 registration_fractional = registration - cast(registration_integral, f32);
        for (i32 i = 0; (i < 6); ++i)
        {
            f32 a = sm_registrations[registration_integral * 6 + i];
            f32 b = sm_registrations[(registration_integral + 1) * 6 + i];
            ss_registration[i] = a + (b - a) * registration_fractional;
        }
        ss_registration[6] = 0.0;

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.0;
            abuf[i] = 0.0;
        }
        f32 f0 = note_to_frequency(p_note) * 0.998;
        i32 base = cb_chord_index() * 4;
        for (i32 note = 0; (note < 4); ++note)
        {
            f32 note_f0 = f0 * cb_ratios[base + note];
            f32 divide_down_gain = constrain(4.0 - note_f0 * 32.0, 0.0, 1.0);
            ss_render(note, note_f0, 0.25 * divide_down_gain, (note & 1) != 0, size);
        }

        f32 cutoff = 2.2 * f0 * semitones_to_ratio(120.0 * p_timbre);
        nsvf_set_f_q_dirty(0, cutoff, 1.0);
        nsvf_set_f_q_dirty(1, cutoff * 1.5, 1.0);
        for (i32 i = 0; (i < size); ++i)
        {
            f32 l = nsvf_lowpass(0, obuf[i]);
            f32 r = nsvf_lowpass(1, abuf[i]);
            obuf[i] = 0.66 * l + 0.33 * r;
            abuf[i] = 0.66 * r + 0.33 * l;
        }

        ens_amount = fabs(p_timbre - 0.5) * 2.0;
        ens_depth = 0.35 + 0.65 * p_timbre;
        ens_process(size);
    }
