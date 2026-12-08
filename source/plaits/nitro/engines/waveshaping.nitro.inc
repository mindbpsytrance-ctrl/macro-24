// Plaits waveshaping engine: plaits/dsp/engine/waveshaping_engine.cc (Emilie Gillet, MIT).
// Slope oscillator -> waveshaper (HARMONICS) -> wavefolder (TIMBRE); MORPH: slope asymmetry.
// AUX: sine folded into the second folder table. Uses lib/oscillator (instances 0, 1).

@INCLUDE ../lib/oscillator.nitro.inc@

    f32 ws_previous_shape = 0.0;
    f32 ws_previous_wavefolder_gain = 0.0;
    f32 ws_previous_overtone_gain = 0.0;

    void waveshaping_init()
    {
        osc_init(0);
        osc_init(1);
        ws_previous_shape = 0.0;
        ws_previous_wavefolder_gain = 0.0;
        ws_previous_overtone_gain = 0.0;
    }

    void waveshaping_reset() { }

    f32 ws_tame(f32 f0_in, f32 harmonics, f32 order)
    {
        f32 f0 = f0_in * harmonics;
        f32 max_f = 0.5 / order;
        f32 max_amount = constrain(1.0 - (f0 - max_f) / (0.5 - max_f), 0.0, 1.0);
        return max_amount * max_amount * max_amount;
    }

    // lookup_table_i16_table[table][i]: inverse tan, inverse sin, linear, bump, double bump (x2).
    f32 ws_shape_at(i32 table, i32 i)
    {
        if (table == 0) return cast(lut_ws_inverse_tan[i], f32);
        if (table == 1) return cast(lut_ws_inverse_sin[i], f32);
        if (table == 2) return cast(lut_ws_linear[i], f32);
        if (table == 3) return cast(lut_ws_bump[i], f32);
        return cast(lut_ws_double_bump[i], f32);
    }

    // InterpolateHermite(lut_fold + 1, index, 512) and the same on lut_fold_2.
    f32 ws_fold(bool second, f32 index_in)
    {
        f32 index = index_in * 512.0;
        i32 i = cast(index, i32);
        f32 f = index - cast(i, f32);
        f32 xm1 = second ? lut_fold_2[i] : lut_fold[i];
        f32 x0 = second ? lut_fold_2[i + 1] : lut_fold[i + 1];
        f32 x1 = second ? lut_fold_2[i + 2] : lut_fold[i + 2];
        f32 x2 = second ? lut_fold_2[i + 3] : lut_fold[i + 3];
        f32 c = (x1 - xm1) * 0.5;
        f32 v = x0 - x1;
        f32 w = c + v;
        f32 a = w + v + (x2 - x0) * 0.5;
        f32 b_neg = w + a;
        return (((a * f) - b_neg) * f + c) * f + x0;
    }

    void waveshaping_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 pw = p_morph * 0.45 + 0.5;

        osc_render(0, 3, f0, pw, size);
        for (i32 i = 0; (i < size); ++i) obuf[i] = osc[i];
        osc_render(1, 3, f0, 0.5, size);
        for (i32 i = 0; (i < size); ++i) abuf[i] = osc[i];

        f32 slope = 3.0 + fabs(p_morph - 0.5) * 5.0;
        f32 shape_amount = fabs(p_harmonics - 0.5) * 2.0;
        f32 shape_amount_attenuation = ws_tame(f0, slope, 16.0);
        f32 wavefolder_gain = p_timbre;
        f32 wavefolder_gain_attenuation = ws_tame(f0, slope * (3.0 + shape_amount * shape_amount_attenuation * 5.0), 12.0);

        f32 fsize = cast(size, f32);
        f32 shape_m = ws_previous_shape;
        f32 shape_inc = (0.5 + (p_harmonics - 0.5) * shape_amount_attenuation - shape_m) / fsize;
        f32 wf_m = ws_previous_wavefolder_gain;
        f32 wf_inc = (0.03 + 0.46 * wavefolder_gain * wavefolder_gain_attenuation - wf_m) / fsize;
        f32 overtone_gain = p_timbre * (2.0 - p_timbre);
        f32 ov_m = ws_previous_overtone_gain;
        f32 ov_inc = (overtone_gain * (2.0 - overtone_gain) - ov_m) / fsize;

        for (i32 i = 0; (i < size); ++i)
        {
            shape_m = shape_m + shape_inc;
            f32 shape = shape_m * 3.9999;
            i32 shape_integral = cast(shape, i32);
            f32 shape_fractional = shape - cast(shape_integral, f32);

            f32 ws_index = 127.0 * obuf[i] + 128.0;
            i32 ws_index_integral = cast(ws_index, i32);
            f32 ws_index_fractional = ws_index - cast(ws_index_integral, f32);
            ws_index_integral = ws_index_integral & 255;

            f32 x0 = ws_shape_at(shape_integral, ws_index_integral) / 32768.0;
            f32 x1 = ws_shape_at(shape_integral, ws_index_integral + 1) / 32768.0;
            f32 x = x0 + (x1 - x0) * ws_index_fractional;
            f32 y0 = ws_shape_at(shape_integral + 1, ws_index_integral) / 32768.0;
            f32 y1 = ws_shape_at(shape_integral + 1, ws_index_integral + 1) / 32768.0;
            f32 y = y0 + (y1 - y0) * ws_index_fractional;

            f32 mix = x + (y - x) * shape_fractional;
            wf_m = wf_m + wf_inc;
            f32 index = mix * wf_m + 0.5;
            f32 fold = ws_fold(false, index);
            f32 fold_2 = -ws_fold(true, index);

            f32 sine_v = sine(abuf[i] * 0.25 + 0.5);
            obuf[i] = fold;
            ov_m = ov_m + ov_inc;
            abuf[i] = sine_v + (fold_2 - sine_v) * ov_m;
        }
        ws_previous_shape = shape_m;
        ws_previous_wavefolder_gain = wf_m;
        ws_previous_overtone_gain = ov_m;
    }
