// plaits/dsp/physical_modelling/string.cc, delay_line.h (Emilie Gillet, MIT): String, a
// Karplus-Strong string with dispersion or curved-bridge non-linearity. Up to 3 instances;
// instance k uses SVF 3 + k for its damping filter. st_process adds to obuf, reading its
// excitation from temp.

@INCLUDE stmlib_filter.nitro.inc@

    f32[3072] st_line;      // DelayLine<float, 1024> x3
    i32[3] st_wp;
    f32[768] st_stretch;    // DelayLine<float, 256> x3
    i32[3] st_swp;
    f32[3] st_delay;
    f32[3] st_dispersion_noise;
    f32[3] st_curved_bridge;
    f32[3] st_src_phase;
    f32[3] st_out_0;
    f32[3] st_out_1;
    f32[3] st_dc_pole;
    f32[3] st_dc_x;
    f32[3] st_dc_y;

    void st_reset(i32 k)
    {
        for (i32 i = 0; (i < 1024); ++i) st_line[k * 1024 + i] = 0.0;
        st_wp[k] = 0;
        for (i32 i = 0; (i < 256); ++i) st_stretch[k * 256 + i] = 0.0;
        st_swp[k] = 0;
        svf_init(3 + k);
        st_dc_x[k] = 0.0;
        st_dc_y[k] = 0.0;
        st_dc_pole[k] = 1.0 - 20.0 / sample_rate();
        st_dispersion_noise[k] = 0.0;
        st_curved_bridge[k] = 0.0;
        st_out_0[k] = 0.0;
        st_out_1[k] = 0.0;
        st_src_phase[k] = 0.0;
    }

    void st_init(i32 k)
    {
        st_delay[k] = 100.0;
        st_reset(k);
    }

    void st_write(i32 k, f32 s)
    {
        st_line[k * 1024 + st_wp[k]] = s;
        st_wp[k] = (st_wp[k] - 1 + 1024) & 1023;
    }

    f32 st_read(i32 k, f32 delay)
    {
        i32 delay_integral = cast(delay, i32);
        f32 delay_fractional = delay - cast(delay_integral, f32);
        f32 a = st_line[k * 1024 + ((st_wp[k] + delay_integral) & 1023)];
        f32 b = st_line[k * 1024 + ((st_wp[k] + delay_integral + 1) & 1023)];
        return a + (b - a) * delay_fractional;
    }

    f32 st_read_hermite(i32 k, f32 delay)
    {
        i32 delay_integral = cast(delay, i32);
        f32 delay_fractional = delay - cast(delay_integral, f32);
        i32 t = st_wp[k] + delay_integral + 1024;
        i32 o = k * 1024;
        f32 xm1 = st_line[o + ((t - 1) & 1023)];
        f32 x0 = st_line[o + (t & 1023)];
        f32 x1 = st_line[o + ((t + 1) & 1023)];
        f32 x2 = st_line[o + ((t + 2) & 1023)];
        f32 c = (x1 - xm1) * 0.5;
        f32 v = x0 - x1;
        f32 w = c + v;
        f32 a = w + v + (x2 - x0) * 0.5;
        f32 b_neg = w + a;
        f32 f = delay_fractional;
        return (((a * f) - b_neg) * f + c) * f + x0;
    }

    f32 st_stretch_allpass(i32 k, f32 sample, i32 delay, f32 coefficient)
    {
        f32 read = st_stretch[k * 256 + ((st_swp[k] + delay) & 255)];
        f32 write = sample + coefficient * read;
        st_stretch[k * 256 + st_swp[k]] = write;
        st_swp[k] = (st_swp[k] - 1 + 256) & 255;
        return -write * coefficient + read;
    }

    void st_process(i32 k, f32 f0, f32 non_linearity, f32 brightness_in, f32 damping, i32 size)
    {
        bool dispersion = non_linearity > 0.0;
        f32 non_linearity_amount = dispersion ? non_linearity : -non_linearity;
        f32 brightness = brightness_in;

        f32 delay = constrain(1.0 / f0, 4.0, 1024.0 - 4.0);
        f32 src_ratio = delay * f0;
        if (src_ratio >= 0.9999)
        {
            st_src_phase[k] = 1.0;
            src_ratio = 1.0;
        }

        f32 damping_cutoff = fmin(12.0 + damping * damping * 60.0 + brightness * 24.0, 84.0);
        f32 damping_f = fmin(f0 * semitones_to_ratio(damping_cutoff), 0.499);
        if (damping >= 0.95)
        {
            f32 to_infinite = 20.0 * (damping - 0.95);
            brightness = brightness + to_infinite * (1.0 - brightness);
            damping_f = damping_f + to_infinite * (0.4999 - damping_f);
            damping_cutoff = damping_cutoff + to_infinite * (128.0 - damping_cutoff);
        }
        svf_set_g_q(3 + k, tan_fast(damping_f), 0.5);

        f32 dc_index = damping_cutoff * 1.0;
        i32 dc_integral = cast(dc_index, i32);
        f32 dc_fractional = dc_index - cast(dc_integral, f32);
        f32 dca = lut_svf_shift[dc_integral];
        f32 dcb = lut_svf_shift[dc_integral + 1];
        f32 damping_compensation = dca + (dcb - dca) * dc_fractional;

        f32 dm = st_delay[k];
        f32 dm_inc = (delay * damping_compensation - dm) / cast(size, f32);

        f32 stretch_point = non_linearity_amount * (2.0 - non_linearity_amount) * 0.225;
        f32 stretch_correction = constrain((160.0 / sample_rate()) * delay, 1.0, 2.1);
        f32 noise_amount_sqrt = non_linearity_amount > 0.75 ? 4.0 * (non_linearity_amount - 0.75) : 0.0;
        f32 noise_amount = noise_amount_sqrt * noise_amount_sqrt * 0.1;
        f32 noise_filter = 0.06 + 0.94 * brightness * brightness;
        f32 bridge_curving_sqrt = non_linearity_amount;
        f32 bridge_curving = bridge_curving_sqrt * bridge_curving_sqrt * 0.01;
        f32 ap_gain = -0.618 * non_linearity_amount / (0.15 + fabs(non_linearity_amount));

        for (i32 i = 0; (i < size); ++i)
        {
            st_src_phase[k] = st_src_phase[k] + src_ratio;
            if (st_src_phase[k] > 1.0)
            {
                st_src_phase[k] = st_src_phase[k] - 1.0;
                dm = dm + dm_inc;
                f32 d = dm;
                f32 s = 0.0;
                if (dispersion)
                {
                    f32 noise = rng_float() - 0.5;
                    st_dispersion_noise[k] = st_dispersion_noise[k] + noise_filter * (noise - st_dispersion_noise[k]);
                    d = d * (1.0 + st_dispersion_noise[k] * noise_amount);
                    f32 ap_delay = d * stretch_point;
                    f32 main_delay = d - ap_delay * (0.408 - stretch_point * 0.308) * stretch_correction;
                    if (ap_delay >= 4.0 && main_delay >= 4.0)
                    {
                        s = st_read(k, main_delay);
                        s = st_stretch_allpass(k, s, cast(ap_delay, i32), ap_gain);
                    }
                    else
                    {
                        s = st_read_hermite(k, d);
                    }
                }
                else
                {
                    d = d * (1.0 - st_curved_bridge[k] * bridge_curving);
                    s = st_read_hermite(k, d);
                    f32 value = fabs(s) - 0.025;
                    f32 sign = s > 0.0 ? 1.0 : -1.5;
                    st_curved_bridge[k] = (fabs(value) + value) * sign;
                }

                s = s + temp[i];
                s = constrain(s, -20.0, 20.0);
                f32 old_x = st_dc_x[k];
                st_dc_x[k] = s;
                s = st_dc_y[k] * st_dc_pole[k] + s - old_x;
                st_dc_y[k] = s;
                svf_tick(3 + k, s);
                s = svf_lp;
                st_write(k, s);
                st_out_1[k] = st_out_0[k];
                st_out_0[k] = s;
            }
            obuf[i] = obuf[i] + (st_out_1[k] + (st_out_0[k] - st_out_1[k]) * st_src_phase[k]);
        }
        st_delay[k] = dm;
    }
