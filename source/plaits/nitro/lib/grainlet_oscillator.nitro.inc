// plaits/dsp/oscillator/grainlet_oscillator.h (Emilie Gillet, MIT), up to 2 instances.
// gr_render(k, ...) writes osc[0 .. size).

    f32[2] gr_carrier_phase;
    f32[2] gr_formant_phase;
    f32[2] gr_next_sample;
    f32[2] gr_carrier_frequency;
    f32[2] gr_formant_frequency;
    f32[2] gr_carrier_shape;
    f32[2] gr_carrier_bleed;

    void gr_init(i32 k)
    {
        gr_carrier_phase[k] = 0.0;
        gr_formant_phase[k] = 0.0;
        gr_next_sample[k] = 0.0;
        gr_carrier_frequency[k] = 0.0;
        gr_formant_frequency[k] = 0.0;
        gr_carrier_shape[k] = 0.0;
        gr_carrier_bleed[k] = 0.0;
    }

    f32 gr_carrier(f32 phase_in, f32 shape_in)
    {
        f32 phase = phase_in;
        f32 shape = shape_in * 3.0;
        i32 shape_integral = cast(shape, i32);
        f32 shape_fractional = shape - cast(shape_integral, f32);
        f32 t = 1.0 - shape_fractional;
        if (shape_integral == 0)
        {
            phase = phase * (1.0 + t * t * t * 15.0);
            if (phase >= 1.0) phase = 1.0;
            phase = phase + 0.75;
        }
        else if (shape_integral == 1)
        {
            f32 breakpoint = 0.001 + 0.499 * t * t * t;
            if (phase < breakpoint)
            {
                phase = phase * (0.5 / breakpoint);
            }
            else
            {
                phase = 0.5 + (phase - breakpoint) * 0.5 / (1.0 - breakpoint);
            }
            phase = phase + 0.75;
        }
        else
        {
            t = 1.0 - t;
            phase = 0.25 + phase * (0.5 + t * t * t * 14.5);
            if (phase >= 0.75) phase = 0.75;
        }
        return (sine(phase) + 1.0) * 0.25;
    }

    f32 gr_grainlet(f32 carrier_phase, f32 formant_phase, f32 shape, f32 bleed)
    {
        f32 carrier = gr_carrier(carrier_phase, shape);
        f32 formant = sine(formant_phase);
        return carrier * (formant + bleed) / (1.0 + bleed);
    }

    void gr_render(i32 k, f32 carrier_frequency_in, f32 formant_frequency_in, f32 carrier_shape, f32 carrier_bleed, i32 size)
    {
        f32 carrier_frequency = carrier_frequency_in;
        f32 formant_frequency = formant_frequency_in;
        if (carrier_frequency >= kMaxFrequency * 0.5) carrier_frequency = kMaxFrequency * 0.5;
        if (formant_frequency >= kMaxFrequency) formant_frequency = kMaxFrequency;

        f32 fsize = cast(size, f32);
        f32 cf = gr_carrier_frequency[k];
        f32 cf_inc = (carrier_frequency - cf) / fsize;
        f32 ff = gr_formant_frequency[k];
        f32 ff_inc = (formant_frequency - ff) / fsize;
        f32 cs = gr_carrier_shape[k];
        f32 cs_inc = (carrier_shape - cs) / fsize;
        f32 cb = gr_carrier_bleed[k];
        f32 cb_inc = (carrier_bleed - cb) / fsize;

        f32 carrier_phase = gr_carrier_phase[k];
        f32 formant_phase = gr_formant_phase[k];
        f32 next_sample = gr_next_sample[k];

        for (i32 i = 0; (i < size); ++i)
        {
            f32 this_sample = next_sample;
            next_sample = 0.0;
            cf = cf + cf_inc;
            f32 f0 = cf;
            ff = ff + ff_inc;
            f32 f1 = ff;

            carrier_phase = carrier_phase + f0;
            if (carrier_phase >= 1.0)
            {
                carrier_phase = carrier_phase - 1.0;
                f32 reset_time = carrier_phase / f0;
                f32 before = gr_grainlet(1.0, formant_phase + (1.0 - reset_time) * f1,
                                         cs + cs_inc * (1.0 - reset_time), cb + cb_inc * (1.0 - reset_time));
                f32 after = gr_grainlet(0.0, 0.0, cs + cs_inc * 1.0, cb + cb_inc * 1.0);
                f32 discontinuity = after - before;
                this_sample = this_sample + discontinuity * this_blep(reset_time);
                next_sample = next_sample + discontinuity * next_blep(reset_time);
                formant_phase = reset_time * f1;
            }
            else
            {
                formant_phase = formant_phase + f1;
                if (formant_phase >= 1.0) formant_phase = formant_phase - 1.0;
            }
            cs = cs + cs_inc;
            cb = cb + cb_inc;
            next_sample = next_sample + gr_grainlet(carrier_phase, formant_phase, cs, cb);
            osc[i] = this_sample;
        }

        gr_carrier_phase[k] = carrier_phase;
        gr_formant_phase[k] = formant_phase;
        gr_next_sample[k] = next_sample;
        gr_carrier_frequency[k] = cf;
        gr_formant_frequency[k] = ff;
        gr_carrier_shape[k] = cs;
        gr_carrier_bleed[k] = cb;
    }
