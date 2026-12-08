// plaits/dsp/engine2/wave_terrain_engine.cc (Emilie Gillet, MIT): a circular path over 8
// terrains (5 formulas, 3 wavetable banks read as terrains), 2x oversampled. No user terrain.
// OUT = terrain height, AUX = sine of path + height.

@INCLUDE ../lib/fast_sine_oscillator.nitro.inc@

    f32 wt2_offset = 0.0;
    f32 wt2_terrain = 0.0;

    void terrain_init()
    {
        fs_init(0);
        wt2_offset = 0.0;
        wt2_terrain = 0.0;
    }

    void terrain_reset() { }

    f32 wt2_squash(f32 x_in, f32 a)
    {
        f32 x = x_in * a;
        return x / (1.0 + fabs(x));
    }

    f32 wt2_integrated(i32 base, i32 index_integral, f32 index_fractional)
    {
        f32 a = cast(wav_integrated_waves[base + index_integral], f32);
        f32 b = cast(wav_integrated_waves[base + index_integral + 1], f32);
        f32 c = cast(wav_integrated_waves[base + index_integral + 2], f32);
        f32 t = index_fractional;
        return (b - a) + (c - b - b + a) * t;
    }

    f32 wt2_lookup_wt(f32 x, f32 y, i32 bank)
    {
        f32 sample = (y + 1.0) * 0.5 * 128.0;
        f32 wt = (x + 1.0) * 0.5 * 63.0;
        i32 waves = bank * 64 * 132;
        i32 sample_integral = cast(sample, i32);
        f32 sample_fractional = sample - cast(sample_integral, f32);
        i32 wt_integral = cast(wt, i32);
        f32 wt_fractional = wt - cast(wt_integral, f32);
        waves = waves + wt_integral * 132;
        f32 xy0 = wt2_integrated(waves, sample_integral, sample_fractional);
        waves = waves + 132;
        f32 xy1 = wt2_integrated(waves, sample_integral, sample_fractional);
        return (xy0 + (xy1 - xy0) * wt_fractional) * (1.0 / 1024.0);
    }

    f32 wt2_terrain_value(f32 x, f32 y, i32 terrain_index)
    {
        f32 k = 4.0;
        if (terrain_index == 0)
        {
            return (wt2_squash(sine(k + x * 1.273), 2.0) - sine(k + y * (x + 1.571) * 0.637)) * 0.57;
        }
        if (terrain_index == 1)
        {
            f32 xy = x * y;
            return sine(k + sine(k + (x + y) * 0.637) / (0.2 + xy * xy) * 0.159);
        }
        if (terrain_index == 2)
        {
            f32 xy = x * y;
            return sine(k + sine(k + 2.387 * xy) / (0.350 + xy * xy) * 0.159);
        }
        if (terrain_index == 3)
        {
            f32 xy = x * y;
            f32 xys = (x - 0.25) * (y + 0.25);
            return sine(k + xy / (2.0 + fabs(5.0 * xys)) * 6.366);
        }
        if (terrain_index == 4)
        {
            return sine(0.159 / (0.170 + fabs(y - 0.25)) + 0.477 / (0.350 + fabs((x + 0.5) * (y + 1.5))) + k);
        }
        if (terrain_index >= 5 && terrain_index <= 7)
        {
            return wt2_lookup_wt(x, y, 2 - (terrain_index - 5));
        }
        return 0.0;
    }

    void terrain_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 kScale = 0.5;
        f32 f0 = note_to_frequency(p_note);
        f32 attenuation = fmax(1.0 - 8.0 * f0, 0.0);
        f32 radius = 0.1 + 0.9 * p_timbre * attenuation * (2.0 - attenuation);
        fs_render_quadrature(0, f0 * kScale, radius, size * 2);   // path_x -> temp, path_y -> osc

        f32 fsize = cast(size, f32);
        f32 om = wt2_offset;
        f32 om_inc = (1.9 * p_morph - 1.0 - om) / fsize;
        f32 tm = wt2_terrain;
        f32 tm_inc = (fmin(p_harmonics * 1.05, 1.0) * (8.0 - 1.0001) - tm) / fsize;

        i32 ij = 0;
        for (i32 i = 0; (i < size); ++i)
        {
            om = om + om_inc;
            f32 x_offset = om;
            tm = tm + tm_inc;
            f32 zz = tm;
            i32 z_integral = cast(zz, i32);
            f32 z_fractional = zz - cast(z_integral, f32);
            f32 out_s = 0.0;
            f32 aux_s = 0.0;
            for (i32 j = 0; (j < 2); ++j)
            {
                f32 x = temp[ij] * (1.0 - fabs(x_offset)) + x_offset;
                f32 y = osc[ij];
                ij = ij + 1;
                f32 z0 = wt2_terrain_value(x, y, z_integral);
                f32 z1 = wt2_terrain_value(x, y, z_integral + 1);
                f32 z = z0 + (z1 - z0) * z_fractional;
                out_s = out_s + z;
                aux_s = aux_s + (y + z);
            }
            obuf[i] = kScale * out_s;
            abuf[i] = sine(1.0 + 0.5 * kScale * aux_s);
        }
        wt2_offset = om;
        wt2_terrain = tm;
    }
