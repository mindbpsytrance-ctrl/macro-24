// plaits/dsp/drums/synthetic_snare_drum.h (Emilie Gillet, MIT): 909-style snare, one instance.
// OnePole 0 = drum low-pass, OnePole 1 = snare high-pass, SVF 6 = snare low-pass.
// ssd_render writes abuf.

    f32[2] ssd_phase;
    f32 ssd_drum_amplitude = 0.0;
    f32 ssd_snare_amplitude = 0.0;
    f32 ssd_fm = 0.0;
    f32 ssd_sustain_gain = 0.0;
    i32 ssd_hold_counter = 0;

    void ssd_init()
    {
        ssd_phase[0] = 0.0;
        ssd_phase[1] = 0.0;
        ssd_drum_amplitude = 0.0;
        ssd_snare_amplitude = 0.0;
        ssd_fm = 0.0;
        ssd_hold_counter = 0;
        ssd_sustain_gain = 0.0;
        op_init(0);
        op_init(1);
        svf_init(6);
    }

    f32 ssd_distorted_sine(f32 phase)
    {
        f32 triangle = (phase < 0.5 ? phase : 1.0 - phase) * 4.0 - 1.3;
        return 2.0 * triangle / (1.0 + fabs(triangle));
    }

    void ssd_render(bool sustain, bool trigger, f32 accent, f32 f0, f32 fm_amount_in, f32 decay, f32 snappy_in, i32 size)
    {
        f32 snappy = snappy_in;
        f32 decay_xt = decay * (1.0 + decay * (decay - 1.0));
        f32 fm_amount = fm_amount_in * fm_amount_in;
        f32 drum_decay = 1.0 - 1.0 / (0.015 * sample_rate()) *
            semitones_to_ratio(-decay_xt * 72.0 - fm_amount * 12.0 + snappy * 7.0);
        f32 snare_decay = 1.0 - 1.0 / (0.01 * sample_rate()) *
            semitones_to_ratio(-decay * 60.0 - snappy * 7.0);
        f32 fm_decay = 1.0 - 1.0 / (0.007 * sample_rate());

        snappy = constrain(snappy * 1.1 - 0.05, 0.0, 1.0);
        f32 drum_level = sqrt(1.0 - snappy);
        f32 snare_level = sqrt(snappy);
        f32 snare_f_min = fmin(10.0 * f0, 0.5);
        f32 snare_f_max = fmin(35.0 * f0, 0.5);

        op_set_g(1, tan_fast(snare_f_min));
        svf_set_g_q(6, tan_fast(snare_f_max), 0.5 + 2.0 * snappy);
        op_set_g(0, tan_fast(3.0 * f0));

        if (trigger)
        {
            ssd_drum_amplitude = 0.3 + 0.7 * accent;
            ssd_snare_amplitude = ssd_drum_amplitude;
            ssd_fm = 1.0;
            ssd_phase[0] = 0.0;
            ssd_phase[1] = 0.0;
            ssd_hold_counter = cast((0.04 + decay * 0.03) * sample_rate(), i32);
        }

        f32 sg = ssd_sustain_gain;
        f32 sg_inc = (accent * decay - sg) / cast(size, f32);
        for (i32 n = 0; (n < size); ++n)
        {
            i32 remaining = size - 1 - n;   // `size` inside upstream's while (size--)
            if (sustain)
            {
                sg = sg + sg_inc;
                ssd_snare_amplitude = sg;
                ssd_drum_amplitude = ssd_snare_amplitude;
                ssd_fm = 0.0;
            }
            else
            {
                ssd_drum_amplitude = ssd_drum_amplitude *
                    ((ssd_drum_amplitude > 0.03 || (remaining & 1) == 0) ? drum_decay : 1.0);
                if (ssd_hold_counter != 0)
                {
                    ssd_hold_counter = ssd_hold_counter - 1;
                }
                else
                {
                    ssd_snare_amplitude = ssd_snare_amplitude * snare_decay;
                }
                ssd_fm = ssd_fm * fm_decay;
            }

            f32 reset_noise = 0.0;
            f32 reset_noise_amount = constrain((0.125 - f0) * 8.0, 0.0, 1.0);
            reset_noise_amount = reset_noise_amount * reset_noise_amount;
            reset_noise_amount = reset_noise_amount * fm_amount;
            reset_noise = reset_noise + (ssd_phase[0] > 0.5 ? -1.0 : 1.0);
            reset_noise = reset_noise + (ssd_phase[1] > 0.5 ? -1.0 : 1.0);
            reset_noise = reset_noise * (reset_noise_amount * 0.025);

            f32 f = f0 * (1.0 + fm_amount * (4.0 * ssd_fm));
            ssd_phase[0] = ssd_phase[0] + f;
            ssd_phase[1] = ssd_phase[1] + f * 1.47;
            if (reset_noise_amount > 0.1)
            {
                if (ssd_phase[0] >= 1.0 + reset_noise) ssd_phase[0] = 1.0 - ssd_phase[0];
                if (ssd_phase[1] >= 1.0 + reset_noise) ssd_phase[1] = 1.0 - ssd_phase[1];
            }
            else
            {
                if (ssd_phase[0] >= 1.0) ssd_phase[0] = ssd_phase[0] - 1.0;
                if (ssd_phase[1] >= 1.0) ssd_phase[1] = ssd_phase[1] - 1.0;
            }

            f32 drum = -0.1;
            drum = drum + ssd_distorted_sine(ssd_phase[0]) * 0.60;
            drum = drum + ssd_distorted_sine(ssd_phase[1]) * 0.25;
            drum = drum * (ssd_drum_amplitude * drum_level);
            drum = op_lp(0, drum);

            f32 noise = rng_float();
            svf_tick(6, noise);
            f32 snare = op_hp(1, svf_lp);
            snare = (snare + 0.1) * (ssd_snare_amplitude + ssd_fm) * snare_level;
            abuf[n] = snare + drum;
        }
        ssd_sustain_gain = sg;
    }
