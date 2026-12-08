// plaits/dsp/noise/clocked_noise.h (Emilie Gillet, MIT), up to 2 instances.
// cn_render writes osc[0 .. size).

    f32[2] cn_phase;
    f32[2] cn_sample;
    f32[2] cn_next_sample;
    f32[2] cn_frequency;

    void cn_init(i32 k)
    {
        cn_phase[k] = 0.0;
        cn_sample[k] = 0.0;
        cn_next_sample[k] = 0.0;
        cn_frequency[k] = 0.001;
    }

    void cn_render(i32 k, bool sync, f32 frequency_in, i32 size)
    {
        f32 frequency = constrain(frequency_in, 0.0, 1.0);
        f32 fm = cn_frequency[k];
        f32 fm_inc = (frequency - fm) / cast(size, f32);
        f32 next_sample = cn_next_sample[k];
        f32 sample = cn_sample[k];
        f32 phase = cn_phase[k];
        if (sync) phase = 1.0;
        for (i32 i = 0; (i < size); ++i)
        {
            f32 this_sample = next_sample;
            next_sample = 0.0;
            fm = fm + fm_inc;
            f32 f = fm;
            f32 raw_sample = rng_float() * 2.0 - 1.0;
            f32 raw_amount = constrain(4.0 * (f - 0.25), 0.0, 1.0);
            phase = phase + f;
            if (phase >= 1.0)
            {
                phase = phase - 1.0;
                f32 t = phase / f;
                f32 discontinuity = raw_sample - sample;
                this_sample = this_sample + discontinuity * this_blep(t);
                next_sample = next_sample + discontinuity * next_blep(t);
                sample = raw_sample;
            }
            next_sample = next_sample + sample;
            osc[i] = this_sample + raw_amount * (raw_sample - this_sample);
        }
        cn_next_sample[k] = next_sample;
        cn_sample[k] = sample;
        cn_phase[k] = phase;
        cn_frequency[k] = fm;
    }
