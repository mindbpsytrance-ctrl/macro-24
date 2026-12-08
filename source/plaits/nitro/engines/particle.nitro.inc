// plaits/dsp/engine/particle_engine.cc, plaits/dsp/noise/particle.h (Emilie Gillet, MIT):
// 6 dust generators through randomized band-passes (OUT, then low-pass and diffuser),
// raw dust on AUX.

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/diffuser.nitro.inc@

    f32[6] pt_pre_gain;

    void particle_init()
    {
        for (i32 i = 0; (i < 6); ++i)
        {
            pt_pre_gain[i] = 0.0;
            svf_init(i);
        }
        df_init();
        svf_init(6);
    }

    void particle_reset() { df_reset(); }

    void pt_render(i32 k, bool sync, f32 density, f32 gain, f32 frequency, f32 spread, f32 q, i32 size)
    {
        f32 u = rng_float();
        if (sync) u = density;
        bool can_randomize_frequency = true;
        for (i32 i = 0; (i < size); ++i)
        {
            f32 s = 0.0;
            if (u <= density)
            {
                s = u * gain;
                if (can_randomize_frequency)
                {
                    f32 u2 = 2.0 * rng_float() - 1.0;
                    f32 f = fmin(semitones_to_ratio(spread * u2) * frequency, 0.25);
                    pt_pre_gain[k] = 0.5 / sqrt(q * f * sqrt(density));
                    svf_set_g_q(k, tan_dirty(f), q);
                    can_randomize_frequency = false;
                }
            }
            abuf[i] = abuf[i] + s;
            svf_tick(k, pt_pre_gain[k] * s);
            obuf[i] = obuf[i] + svf_bp;
            u = rng_float();
        }
    }

    void particle_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 density_sqrt = note_to_frequency(60.0 + p_timbre * p_timbre * 72.0);
        f32 density = density_sqrt * density_sqrt * (1.0 / 6.0);
        f32 gain = 1.0 / density;
        f32 q_sqrt = semitones_to_ratio(p_morph >= 0.5 ? (p_morph - 0.5) * 120.0 : 0.0);
        f32 q = 0.5 + q_sqrt * q_sqrt;
        f32 spread = 48.0 * p_harmonics * p_harmonics;
        f32 raw_diffusion_sqrt = 2.0 * fabs(p_morph - 0.5);
        f32 raw_diffusion = raw_diffusion_sqrt * raw_diffusion_sqrt;
        f32 diffusion = p_morph < 0.5 ? raw_diffusion : 0.0;
        bool sync = (p_trigger & 1) != 0;

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.0;
            abuf[i] = 0.0;
        }
        for (i32 k = 0; (k < 6); ++k)
        {
            pt_render(k, sync, density, gain, f0, spread, q, size);
        }
        svf_set_g_q(6, tan_dirty(fmin(f0, 0.49)), 0.5);
        for (i32 i = 0; (i < size); ++i)
        {
            svf_tick(6, obuf[i]);
            obuf[i] = svf_lp;
        }
        df_process(0.8 * diffusion * diffusion, 0.5 * diffusion + 0.25, size);
    }
