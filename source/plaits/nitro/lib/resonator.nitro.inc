// plaits/dsp/physical_modelling/resonator.h/.cc (Emilie Gillet, MIT): ResonatorSvf<n> banks
// and the 24-mode Resonator (one instance). SVF states: modes 0..23, then slot 24 for one
// ResonatorSvf<1> (the modal voice's excitation filter).

    f32[32] rsvf_state_1;
    f32[32] rsvf_state_2;
    f32[4] rsvf_f;
    f32[4] rsvf_q;
    f32[4] rsvf_gain;
    f32[4] rsvf_g;
    f32[4] rsvf_h;
    f32[4] rsvf_rpg;
    f32[4] rsvf_s1;
    f32[4] rsvf_s2;
    f32[24] rs_mode_amplitude;
    i32 rs_resolution = 24;

    void rsvf_init(i32 base, i32 n)
    {
        for (i32 i = 0; (i < n); ++i)
        {
            rsvf_state_1[base + i] = 0.0;
            rsvf_state_2[base + i] = 0.0;
        }
    }

    // Process<mode, add>(rsvf_f, rsvf_q, rsvf_gain, in = temp, out): out is obuf when
    // to_obuf (adding when add), else temp (in place).
    void rsvf_process(i32 base, i32 n, bool lowpass, bool add, bool to_obuf, i32 size)
    {
        for (i32 i = 0; (i < n); ++i)
        {
            f32 g = tan_fast(rsvf_f[i]);
            f32 r = 1.0 / rsvf_q[i];
            rsvf_g[i] = g;
            rsvf_h[i] = 1.0 / (1.0 + r * g + g * g);
            rsvf_rpg[i] = r + g;
            rsvf_s1[i] = rsvf_state_1[base + i];
            rsvf_s2[i] = rsvf_state_2[base + i];
        }
        for (i32 j = 0; (j < size); ++j)
        {
            f32 s_in = temp[j];
            f32 s_out = 0.0;
            for (i32 i = 0; (i < n); ++i)
            {
                f32 g = rsvf_g[i];
                f32 hp = (s_in - rsvf_rpg[i] * rsvf_s1[i] - rsvf_s2[i]) * rsvf_h[i];
                f32 bp = g * hp + rsvf_s1[i];
                rsvf_s1[i] = g * hp + bp;
                f32 lp = g * bp + rsvf_s2[i];
                rsvf_s2[i] = g * bp + lp;
                s_out = s_out + rsvf_gain[i] * (lowpass ? lp : bp);
            }
            if (to_obuf)
            {
                obuf[j] = add ? obuf[j] + s_out : s_out;
            }
            else
            {
                temp[j] = add ? temp[j] + s_out : s_out;
            }
        }
        for (i32 i = 0; (i < n); ++i)
        {
            rsvf_state_1[base + i] = rsvf_s1[i];
            rsvf_state_2[base + i] = rsvf_s2[i];
        }
    }

    void rs_init(f32 position, i32 resolution)
    {
        rs_resolution = resolution < 24 ? resolution : 24;
        // CosineOscillator::Init<COSINE_OSCILLATOR_APPROXIMATE>(position)
        f32 frequency = position;
        f32 sign = 16.0;
        frequency = frequency - 0.25;
        if (frequency < 0.0)
        {
            frequency = -frequency;
        }
        else
        {
            if (frequency > 0.5) frequency = frequency - 0.5;
            else sign = -16.0;
        }
        f32 iir = sign * frequency * (1.0 - 2.0 * frequency);
        f32 y1 = iir * 0.25;
        f32 y0 = 0.5;
        for (i32 i = 0; (i < resolution); ++i)
        {
            f32 t = y0;
            y0 = iir * y0 - y1;
            y1 = t;
            rs_mode_amplitude[i] = (t + 0.5) * 0.25;
        }
        rsvf_init(0, 24);
    }

    f32 rs_nth_harmonic_compensation(i32 n, f32 stiffness_in)
    {
        f32 stiffness = stiffness_in;
        f32 stretch_factor = 1.0;
        for (i32 i = 0; (i < n - 1); ++i)
        {
            stretch_factor = stretch_factor + stiffness;
            if (stiffness < 0.0) stiffness = stiffness * 0.93;
            else stiffness = stiffness * 0.98;
        }
        return 1.0 / stretch_factor;
    }

    // In: temp. Adds to obuf.
    void rs_process(f32 f0_in, f32 structure, f32 brightness_in, f32 damping, i32 size)
    {
        f32 si = structure * 64.0;
        i32 si_integral = cast(si, i32);
        f32 si_fractional = si - cast(si_integral, f32);
        f32 sa = lut_stiffness[si_integral];
        f32 sb = lut_stiffness[si_integral + 1];
        f32 stiffness = sa + (sb - sa) * si_fractional;

        f32 f0 = f0_in * rs_nth_harmonic_compensation(3, stiffness);
        f32 harmonic = f0;
        f32 stretch_factor = 1.0;
        f32 q_sqrt = semitones_to_ratio(damping * 79.7);
        f32 q = 500.0 * q_sqrt * q_sqrt;
        f32 brightness = brightness_in * (1.0 - structure * 0.3);
        brightness = brightness * (1.0 - damping * 0.3);
        f32 q_loss = brightness * (2.0 - brightness) * 0.85 + 0.15;

        i32 batch_counter = 0;
        i32 batch = 0;
        for (i32 i = 0; (i < rs_resolution); ++i)
        {
            f32 mode_frequency = harmonic * stretch_factor;
            if (mode_frequency >= 0.499) mode_frequency = 0.499;
            f32 mode_attenuation = 1.0 - mode_frequency * 2.0;
            rsvf_f[batch_counter] = mode_frequency;
            rsvf_q[batch_counter] = 1.0 + mode_frequency * q;
            rsvf_gain[batch_counter] = rs_mode_amplitude[i] * mode_attenuation;
            batch_counter = batch_counter + 1;
            if (batch_counter == 4)
            {
                batch_counter = 0;
                rsvf_process(batch * 4, 4, false, true, true, size);
                batch = batch + 1;
            }
            stretch_factor = stretch_factor + stiffness;
            if (stiffness < 0.0) stiffness = stiffness * 0.93;
            else stiffness = stiffness * 0.98;
            harmonic = harmonic + f0;
            q = q * q_loss;
        }
    }
