// plaits/dsp/engine/noise_engine.cc (Emilie Gillet, MIT): clocked noise through a LP>BP>HP
// SVF (OUT) and two band-passes (AUX).

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/clocked_noise.nitro.inc@

    f32 nz_previous_f0 = 0.0;
    f32 nz_previous_f1 = 0.0;
    f32 nz_previous_q = 0.0;
    f32 nz_previous_mode = 0.0;

    void noise_init()
    {
        cn_init(0);
        cn_init(1);
        svf_init(0);
        svf_init(1);
        svf_init(2);
        nz_previous_f0 = 0.0;
        nz_previous_f1 = 0.0;
        nz_previous_q = 0.0;
        nz_previous_mode = 0.0;
    }

    void noise_reset() { }

    void noise_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0t = note_to_frequency(p_note);
        f32 f1t = note_to_frequency(p_note + p_harmonics * 48.0 - 24.0);
        f32 clock_lowest_note = (p_trigger & 2) != 0 ? 0.0 : -24.0;
        f32 clock_f = note_to_frequency(p_timbre * (128.0 - clock_lowest_note) + clock_lowest_note);
        f32 qt = 0.5 * semitones_to_ratio(p_morph * 120.0);
        bool sync = (p_trigger & 1) != 0;
        cn_render(0, sync, clock_f, size);
        for (i32 i = 0; (i < size); ++i) abuf[i] = osc[i];
        cn_render(1, sync, clock_f * f1t / f0t, size);
        for (i32 i = 0; (i < size); ++i) temp[i] = osc[i];

        f32 fsize = cast(size, f32);
        f32 f0m = nz_previous_f0;
        f32 f0_inc = (f0t - f0m) / fsize;
        f32 f1m = nz_previous_f1;
        f32 f1_inc = (f1t - f1m) / fsize;
        f32 qm = nz_previous_q;
        f32 q_inc = (qt - qm) / fsize;
        f32 mm = nz_previous_mode;
        f32 m_inc = (p_harmonics - mm) / fsize;

        for (i32 i = 0; (i < size); ++i)
        {
            f0m = f0m + f0_inc;
            f1m = f1m + f1_inc;
            qm = qm + q_inc;
            f32 f0 = f0m;
            f32 f1 = f1m;
            f32 q = qm;
            f32 gain = 1.0 / sqrt((0.5 + q) * 40.0 * f0);
            svf_set_g_q(0, tan_accurate(f0), q);
            svf_set_g_q(1, tan_accurate(f0), q);
            svf_set_g_q(2, tan_accurate(f1), q);

            f32 input_1 = abuf[i] * gain;
            f32 input_2 = temp[i] * gain;
            mm = mm + m_inc;
            f32 mode = mm;
            f32 hp_gain = fmin(-mode * 2.0 + 1.0, 0.0);
            f32 bp_gain = 1.0 - 2.0 * fabs(mode - 0.5);
            f32 lp_gain = fmax(1.0 - mode * 2.0, 0.0);
            svf_tick(0, input_1);
            obuf[i] = hp_gain * svf_hp + bp_gain * svf_bp + lp_gain * svf_lp;
            svf_tick(1, input_1);
            f32 a = svf_bp;
            svf_tick(2, input_2);
            abuf[i] = a + svf_bp;
        }
        nz_previous_f0 = f0m;
        nz_previous_f1 = f1m;
        nz_previous_q = qm;
        nz_previous_mode = mm;
    }
