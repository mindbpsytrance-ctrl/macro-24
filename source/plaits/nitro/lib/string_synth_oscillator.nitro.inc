// plaits/dsp/oscillator/string_synth_oscillator.h (Emilie Gillet, MIT): divide-down organ /
// string oscillator, up to 5 instances. ss_render adds 2 * sample to abuf (to_aux) or obuf.
// The registration (7 values) is read from ss_registration.

    f32[5] ss_phase;
    f32[5] ss_next_sample;
    i32[5] ss_segment;
    f32[5] ss_frequency;
    f32[5] ss_saw_8_gain;
    f32[5] ss_saw_4_gain;
    f32[5] ss_saw_2_gain;
    f32[5] ss_saw_1_gain;
    f32[8] ss_registration;
    f32[7] ss_shifted;

    void ss_init(i32 k)
    {
        ss_phase[k] = 0.0;
        ss_next_sample[k] = 0.0;
        ss_segment[k] = 0;
        ss_frequency[k] = 0.001;
        ss_saw_8_gain[k] = 0.0;
        ss_saw_4_gain[k] = 0.0;
        ss_saw_2_gain[k] = 0.0;
        ss_saw_1_gain[k] = 0.0;
    }

    void ss_render(i32 k, f32 frequency_in, f32 gain, bool to_aux, i32 size)
    {
        f32 frequency = frequency_in * 8.0;
        i32 shift = 0;
        while (true)
        {
            if (!(frequency > 0.5)) break;
            shift = shift + 2;
            frequency = frequency * 0.5;
        }
        if (shift < 8)
        {
            for (i32 i = 0; (i < 7); ++i)
            {
                ss_shifted[i] = i < shift ? 0.0 : ss_registration[i - shift];
            }
            f32 fsize = cast(size, f32);
            f32 fm = ss_frequency[k];
            f32 fm_inc = (frequency - fm) / fsize;
            f32 g8 = ss_saw_8_gain[k];
            f32 g8_inc = ((ss_shifted[0] + 2.0 * ss_shifted[1]) * gain - g8) / fsize;
            f32 g4 = ss_saw_4_gain[k];
            f32 g4_inc = ((ss_shifted[2] - ss_shifted[1] + 2.0 * ss_shifted[3]) * gain - g4) / fsize;
            f32 g2 = ss_saw_2_gain[k];
            f32 g2_inc = ((ss_shifted[4] - ss_shifted[3] + 2.0 * ss_shifted[5]) * gain - g2) / fsize;
            f32 g1 = ss_saw_1_gain[k];
            f32 g1_inc = ((ss_shifted[6] - ss_shifted[5]) * gain - g1) / fsize;

            f32 phase = ss_phase[k];
            f32 next_sample = ss_next_sample[k];
            i32 segment = ss_segment[k];
            for (i32 i = 0; (i < size); ++i)
            {
                f32 this_sample = next_sample;
                next_sample = 0.0;
                fm = fm + fm_inc;
                f32 f = fm;
                g8 = g8 + g8_inc;
                g4 = g4 + g4_inc;
                g2 = g2 + g2_inc;
                g1 = g1 + g1_inc;

                phase = phase + f;
                i32 next_segment = cast(phase, i32);
                if (next_segment != segment)
                {
                    f32 discontinuity = 0.0;
                    if (next_segment == 8)
                    {
                        phase = phase - 8.0;
                        next_segment = next_segment - 8;
                        discontinuity = discontinuity - g8;
                    }
                    if ((next_segment & 3) == 0) discontinuity = discontinuity - g4;
                    if ((next_segment & 1) == 0) discontinuity = discontinuity - g2;
                    discontinuity = discontinuity - g1;
                    if (discontinuity != 0.0)
                    {
                        f32 fraction = phase - cast(next_segment, f32);
                        f32 t = fraction / f;
                        this_sample = this_sample + this_blep(t) * discontinuity;
                        next_sample = next_sample + next_blep(t) * discontinuity;
                    }
                }
                segment = next_segment;
                next_sample = next_sample + (phase - 4.0) * g8 * 0.125;
                next_sample = next_sample + (phase - cast(segment & 4, f32) - 2.0) * g4 * 0.25;
                next_sample = next_sample + (phase - cast(segment & 6, f32) - 1.0) * g2 * 0.5;
                next_sample = next_sample + (phase - cast(segment & 7, f32) - 0.5) * g1;
                if (to_aux) abuf[i] = abuf[i] + 2.0 * this_sample;
                else obuf[i] = obuf[i] + 2.0 * this_sample;
            }
            ss_next_sample[k] = next_sample;
            ss_phase[k] = phase;
            ss_segment[k] = segment;
            ss_frequency[k] = fm;
            ss_saw_8_gain[k] = g8;
            ss_saw_4_gain[k] = g4;
            ss_saw_2_gain[k] = g2;
            ss_saw_1_gain[k] = g1;
        }
    }
