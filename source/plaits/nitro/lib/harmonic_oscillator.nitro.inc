// plaits/dsp/oscillator/harmonic_oscillator.h (Emilie Gillet, MIT): HarmonicOscillator<12>,
// a batch of 12 consecutive harmonics by Chebyshev recurrence. Up to 3 instances.
// ho_render(k, first, f, amplitude offset in ho_amplitudes, size) writes (add=false) or adds
// to (add=true) osc[0 .. size).

    f32[3] ho_phase;
    f32[3] ho_frequency;
    f32[36] ho_amplitude;     // interpolation state, 12 per instance
    f32[36] ho_amplitudes;    // the caller's target amplitudes
    f32[12] ho_am_value;
    f32[12] ho_am_inc;

    void ho_init(i32 k)
    {
        ho_phase[k] = 0.0;
        ho_frequency[k] = 0.0;
        for (i32 i = 0; (i < 12); ++i) ho_amplitude[k * 12 + i] = 0.0;
    }

    void ho_render(i32 k, i32 first_harmonic_index, f32 frequency_in, i32 amp_offset, bool add, i32 size)
    {
        f32 frequency = frequency_in;
        if (frequency >= 0.5) frequency = 0.5;

        f32 fsize = cast(size, f32);
        f32 fm = ho_frequency[k];
        f32 fm_inc = (frequency - fm) / fsize;
        for (i32 i = 0; (i < 12); ++i)
        {
            f32 f = frequency * cast(first_harmonic_index + i, f32);
            if (f >= 0.5) f = 0.5;
            f32 v = ho_amplitude[k * 12 + i];
            ho_am_value[i] = v;
            ho_am_inc[i] = (ho_amplitudes[amp_offset + i] * (1.0 - f * 2.0) - v) / fsize;
        }

        f32 phase = ho_phase[k];
        f32 kf = cast(first_harmonic_index, f32);
        for (i32 n = 0; (n < size); ++n)
        {
            fm = fm + fm_inc;
            phase = phase + fm;
            if (phase >= 1.0) phase = phase - 1.0;
            f32 two_x = 2.0 * sine_no_wrap(phase);
            f32 previous = 1.0;
            f32 current = two_x * 0.5;
            if (first_harmonic_index != 1)
            {
                previous = sine(phase * (kf - 1.0) + 0.25);
                current = sine(phase * kf);
            }
            f32 sum = 0.0;
            for (i32 i = 0; (i < 12); ++i)
            {
                f32 a = ho_am_value[i] + ho_am_inc[i];
                ho_am_value[i] = a;
                sum = sum + a * current;
                f32 temp = current;
                current = two_x * current - previous;
                previous = temp;
            }
            osc[n] = add ? osc[n] + sum : sum;
        }

        ho_phase[k] = phase;
        ho_frequency[k] = fm;
        for (i32 i = 0; (i < 12); ++i) ho_amplitude[k * 12 + i] = ho_am_value[i];
    }
