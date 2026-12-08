// plaits/dsp/engine/wavetable_engine.cc (Emilie Gillet, MIT): 4 banks of 8x8 integrated
// waveforms (wav_integrated_waves), trilinear morphing, differentiated output.
// The fourth bank is the factory shuffle (no user data): wave i -> i * 101 % 192.
// AUX = the output quantized to 5 bits.

    f32 wt_phase = 0.0;
    f32 wt_x_pre_lp = 0.0;
    f32 wt_y_pre_lp = 0.0;
    f32 wt_z_pre_lp = 0.0;
    f32 wt_x_lp = 0.0;
    f32 wt_y_lp = 0.0;
    f32 wt_z_lp = 0.0;
    f32 wt_previous_x = 0.0;
    f32 wt_previous_y = 0.0;
    f32 wt_previous_z = 0.0;
    f32 wt_previous_f0 = 0.0;
    f32 wt_diff_lp = 0.0;
    f32 wt_diff_previous = 0.0;
    i32[256] wt_wave_map;     // offset of each (bank, x, y) wave in wav_integrated_waves

    void wavetable_init()
    {
        wt_phase = 0.0;
        wt_x_lp = 0.0;
        wt_y_lp = 0.0;
        wt_z_lp = 0.0;
        wt_x_pre_lp = 0.0;
        wt_y_pre_lp = 0.0;
        wt_z_pre_lp = 0.0;
        wt_previous_x = 0.0;
        wt_previous_y = 0.0;
        wt_previous_z = 0.0;
        wt_previous_f0 = a0;
        wt_diff_previous = 0.0;
        wt_diff_lp = 0.0;
        // LoadUserData(nullptr)
        for (i32 i = 0; (i < 256); ++i)
        {
            i32 w = i;
            if (i >= 192) w = (i * 101) % 192;
            wt_wave_map[i] = w * 132;
        }
    }

    void wavetable_reset() { }

    f32 wt_clamp(f32 x_in, f32 amount)
    {
        f32 x = (x_in - 0.5) * amount;
        x = constrain(x, -0.5, 0.5);
        return x + 0.5;
    }

    f32 wt_read_wave(i32 x, i32 y, i32 z, i32 index_integral, f32 index_fractional)
    {
        i32 base = wt_wave_map[x + y * 8 + z * 64] + index_integral;
        f32 xm1 = cast(wav_integrated_waves[base], f32);
        f32 x0 = cast(wav_integrated_waves[base + 1], f32);
        f32 x1 = cast(wav_integrated_waves[base + 2], f32);
        f32 x2 = cast(wav_integrated_waves[base + 3], f32);
        f32 c = (x1 - xm1) * 0.5;
        f32 v = x0 - x1;
        f32 w = c + v;
        f32 a = w + v + (x2 - x0) * 0.5;
        f32 b_neg = w + a;
        f32 f = index_fractional;
        return (((a * f) - b_neg) * f + c) * f + x0;
    }

    void wavetable_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0_target = note_to_frequency(p_note);

        wt_x_pre_lp = wt_x_pre_lp + 0.2 * (p_timbre * 6.9999 - wt_x_pre_lp);
        wt_y_pre_lp = wt_y_pre_lp + 0.2 * (p_morph * 6.9999 - wt_y_pre_lp);
        wt_z_pre_lp = wt_z_pre_lp + 0.05 * (p_harmonics * 6.9999 - wt_z_pre_lp);

        f32 bx = wt_x_pre_lp;
        f32 by = wt_y_pre_lp;
        f32 bz = wt_z_pre_lp;

        f32 quantization = fmin(fmax(bz - 3.0, 0.0), 1.0);
        f32 lp_coefficient = fmin(fmax(2.0 * f0_target * (4.0 - 3.0 * quantization), 0.01), 0.1);

        i32 bx_i = cast(bx, i32);
        f32 bx_f = bx - cast(bx_i, f32);
        i32 by_i = cast(by, i32);
        f32 by_f = by - cast(by_i, f32);
        i32 bz_i = cast(bz, i32);
        f32 bz_f = bz - cast(bz_i, f32);

        bx_f = bx_f + quantization * (wt_clamp(bx_f, 16.0) - bx_f);
        by_f = by_f + quantization * (wt_clamp(by_f, 16.0) - by_f);
        bz_f = bz_f + quantization * (wt_clamp(bz_f, 16.0) - bz_f);

        f32 fsize = cast(size, f32);
        f32 xm = wt_previous_x;
        f32 xm_inc = (cast(bx_i, f32) + bx_f - xm) / fsize;
        f32 ym = wt_previous_y;
        f32 ym_inc = (cast(by_i, f32) + by_f - ym) / fsize;
        f32 zm = wt_previous_z;
        f32 zm_inc = (cast(bz_i, f32) + bz_f - zm) / fsize;
        f32 f0m = wt_previous_f0;
        f32 f0m_inc = (f0_target - f0m) / fsize;

        for (i32 i = 0; (i < size); ++i)
        {
            f0m = f0m + f0m_inc;
            f32 f0 = f0m;
            f32 gain = (1.0 / (f0 * 131072.0)) * (0.95 - f0);
            f32 cutoff = fmin(128.0 * f0, 1.0);

            xm = xm + xm_inc;
            wt_x_lp = wt_x_lp + lp_coefficient * (xm - wt_x_lp);
            ym = ym + ym_inc;
            wt_y_lp = wt_y_lp + lp_coefficient * (ym - wt_y_lp);
            zm = zm + zm_inc;
            wt_z_lp = wt_z_lp + lp_coefficient * (zm - wt_z_lp);

            f32 x = wt_x_lp;
            f32 y = wt_y_lp;
            f32 z = wt_z_lp;
            i32 x_integral = cast(x, i32);
            f32 x_fractional = x - cast(x_integral, f32);
            i32 y_integral = cast(y, i32);
            f32 y_fractional = y - cast(y_integral, f32);
            i32 z_integral = cast(z, i32);
            f32 z_fractional = z - cast(z_integral, f32);

            wt_phase = wt_phase + f0;
            if (wt_phase >= 1.0) wt_phase = wt_phase - 1.0;

            f32 p = wt_phase * 128.0;
            i32 p_integral = cast(p, i32);
            f32 p_fractional = p - cast(p_integral, f32);

            i32 x0 = x_integral;
            i32 x1 = x_integral + 1;
            i32 y0 = y_integral;
            i32 y1 = y_integral + 1;
            i32 z0 = z_integral;
            i32 z1 = z_integral + 1;
            if (z0 >= 4) z0 = 7 - z0;
            if (z1 >= 4) z1 = 7 - z1;

            f32 x0y0z0 = wt_read_wave(x0, y0, z0, p_integral, p_fractional);
            f32 x1y0z0 = wt_read_wave(x1, y0, z0, p_integral, p_fractional);
            f32 xy0z0 = x0y0z0 + (x1y0z0 - x0y0z0) * x_fractional;
            f32 x0y1z0 = wt_read_wave(x0, y1, z0, p_integral, p_fractional);
            f32 x1y1z0 = wt_read_wave(x1, y1, z0, p_integral, p_fractional);
            f32 xy1z0 = x0y1z0 + (x1y1z0 - x0y1z0) * x_fractional;
            f32 xyz0 = xy0z0 + (xy1z0 - xy0z0) * y_fractional;

            f32 x0y0z1 = wt_read_wave(x0, y0, z1, p_integral, p_fractional);
            f32 x1y0z1 = wt_read_wave(x1, y0, z1, p_integral, p_fractional);
            f32 xy0z1 = x0y0z1 + (x1y0z1 - x0y0z1) * x_fractional;
            f32 x0y1z1 = wt_read_wave(x0, y1, z1, p_integral, p_fractional);
            f32 x1y1z1 = wt_read_wave(x1, y1, z1, p_integral, p_fractional);
            f32 xy1z1 = x0y1z1 + (x1y1z1 - x0y1z1) * x_fractional;
            f32 xyz1 = xy0z1 + (xy1z1 - xy0z1) * y_fractional;

            f32 mix = xyz0 + (xyz1 - xyz0) * z_fractional;
            wt_diff_lp = wt_diff_lp + cutoff * ((mix - wt_diff_previous) - wt_diff_lp);
            wt_diff_previous = mix;
            mix = wt_diff_lp * gain;
            obuf[i] = mix;
            abuf[i] = cast(cast(mix * 32.0, i32), f32) / 32.0;
        }

        wt_previous_x = xm;
        wt_previous_y = ym;
        wt_previous_z = zm;
        wt_previous_f0 = f0m;
    }
