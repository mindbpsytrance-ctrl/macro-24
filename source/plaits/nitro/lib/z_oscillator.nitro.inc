// plaits/dsp/oscillator/z_oscillator.h (Emilie Gillet, MIT), one instance.
// zo_render writes osc[0 .. size).

    f32 zo_carrier_phase = 0.0;
    f32 zo_discontinuity_phase = 0.0;
    f32 zo_formant_phase = 0.0;
    f32 zo_next_sample = 0.0;
    f32 zo_carrier_frequency = 0.0;
    f32 zo_formant_frequency = 0.0;
    f32 zo_carrier_shape = 0.0;
    f32 zo_mode = 0.0;

    void zo_init()
    {
        zo_carrier_phase = 0.0;
        zo_discontinuity_phase = 0.0;
        zo_formant_phase = 0.0;
        zo_next_sample = 0.0;
        zo_carrier_frequency = 0.0;
        zo_formant_frequency = 0.0;
        zo_carrier_shape = 0.0;
        zo_mode = 0.0;
    }

    f32 zo_z(f32 c, f32 d, f32 f, f32 shape_in, f32 mode)
    {
        f32 shape = shape_in;
        f32 ramp_down = 0.5 * (1.0 + sine(0.5 * d + 0.25));
        f32 offset = 0.0;
        f32 phase_shift = 0.0;
        if (mode < 0.333)
        {
            offset = 1.0;
            phase_shift = 0.25 + mode * 1.50;
        }
        else if (mode < 0.666)
        {
            phase_shift = 0.7495 - (mode - 0.33) * 0.75;
            offset = -sine(phase_shift);
        }
        else
        {
            phase_shift = 0.7495 - (mode - 0.33) * 0.75;
            offset = 0.001;
        }
        f32 discontinuity = sine(f + phase_shift);
        f32 contour = 0.0;
        if (shape < 0.5)
        {
            shape = shape * 2.0;
            if (c >= 0.5) ramp_down = ramp_down * shape;
            contour = 1.0 + (sine(c + 0.25) - 1.0) * shape;
        }
        else
        {
            contour = sine(c + shape * 0.5);
        }
        return (ramp_down * (offset + discontinuity) - offset) * contour;
    }

    void zo_render(f32 carrier_frequency_in, f32 formant_frequency_in, f32 carrier_shape, f32 mode, i32 size)
    {
        f32 carrier_frequency = carrier_frequency_in;
        f32 formant_frequency = formant_frequency_in;
        if (carrier_frequency >= kMaxFrequency * 0.5) carrier_frequency = kMaxFrequency * 0.5;
        if (formant_frequency >= kMaxFrequency) formant_frequency = kMaxFrequency;

        f32 fsize = cast(size, f32);
        f32 cf = zo_carrier_frequency;
        f32 cf_inc = (carrier_frequency - cf) / fsize;
        f32 ff = zo_formant_frequency;
        f32 ff_inc = (formant_frequency - ff) / fsize;
        f32 cs = zo_carrier_shape;
        f32 cs_inc = (carrier_shape - cs) / fsize;
        f32 md = zo_mode;
        f32 md_inc = (mode - md) / fsize;

        f32 next_sample = zo_next_sample;
        for (i32 i = 0; (i < size); ++i)
        {
            f32 this_sample = next_sample;
            next_sample = 0.0;
            cf = cf + cf_inc;
            f32 f0 = cf;
            ff = ff + ff_inc;
            f32 f1 = ff;

            zo_discontinuity_phase = zo_discontinuity_phase + 2.0 * f0;
            zo_carrier_phase = zo_carrier_phase + f0;
            if (zo_discontinuity_phase >= 1.0)
            {
                zo_discontinuity_phase = zo_discontinuity_phase - 1.0;
                f32 reset_time = zo_discontinuity_phase / (2.0 * f0);
                f32 carrier_phase_before = zo_carrier_phase >= 1.0 ? 1.0 : 0.5;
                f32 carrier_phase_after = zo_carrier_phase >= 1.0 ? 0.0 : 0.5;
                f32 before = zo_z(carrier_phase_before, 1.0, zo_formant_phase + (1.0 - reset_time) * f1,
                                  cs + cs_inc * (1.0 - reset_time), md + md_inc * (1.0 - reset_time));
                f32 after = zo_z(carrier_phase_after, 0.0, 0.0, cs + cs_inc * 1.0, md + md_inc * 1.0);
                f32 discontinuity = after - before;
                this_sample = this_sample + discontinuity * this_blep(reset_time);
                next_sample = next_sample + discontinuity * next_blep(reset_time);
                zo_formant_phase = reset_time * f1;
                if (zo_carrier_phase > 1.0) zo_carrier_phase = zo_discontinuity_phase * 0.5;
            }
            else
            {
                zo_formant_phase = zo_formant_phase + f1;
                if (zo_formant_phase >= 1.0) zo_formant_phase = zo_formant_phase - 1.0;
            }
            if (zo_carrier_phase >= 1.0) zo_carrier_phase = zo_carrier_phase - 1.0;

            cs = cs + cs_inc;
            md = md + md_inc;
            next_sample = next_sample + zo_z(zo_carrier_phase, zo_discontinuity_phase, zo_formant_phase, cs, md);
            osc[i] = this_sample;
        }
        zo_next_sample = next_sample;
        zo_carrier_frequency = cf;
        zo_formant_frequency = ff;
        zo_carrier_shape = cs;
        zo_mode = md;
    }
