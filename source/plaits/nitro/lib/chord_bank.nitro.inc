// plaits/dsp/chords/chord_bank.cc (Emilie Gillet, MIT): the 11 factory chords (not JON_CHORDS).
// Uses hysteresis quantizer instance 0.

@INCLUDE hysteresis_quantizer.nitro.inc@

    f32[44] cb_chords;
    f32[44] cb_ratios;
    i32[11] cb_note_count;
    f32[4] cb_sorted_ratios;
    f32[5] cb_out_ratios;       // ComputeChordInversion's outputs
    f32[5] cb_out_amplitudes;

    void cb_init()
    {
        cb_chords = [0.0, 0.01, 11.99, 12.0,
                     0.0, 7.0, 7.01, 12.0,
                     0.0, 5.0, 7.0, 12.0,
                     0.0, 3.0, 7.0, 12.0,
                     0.0, 3.0, 7.0, 10.0,
                     0.0, 3.0, 10.0, 14.0,
                     0.0, 3.0, 10.0, 17.0,
                     0.0, 2.0, 9.0, 16.0,
                     0.0, 4.0, 11.0, 14.0,
                     0.0, 4.0, 7.0, 11.0,
                     0.0, 4.0, 7.0, 12.0];
        hq_init(0, 11, 0.075, false);
    }

    i32 cb_chord_index() { return hq_value[0]; }

    void cb_sort()
    {
        i32 c = cb_chord_index();
        for (i32 i = 0; (i < 4); ++i)
        {
            f32 r = cb_ratios[c * 4 + i];
            while (true)
            {
                if (!(r > 2.0)) break;
                r = r * 0.5;
            }
            cb_sorted_ratios[i] = r;
        }
        for (i32 i = 1; (i < 4); ++i)
        {
            for (i32 j = i; (j > 0); --j)
            {
                if (cb_sorted_ratios[j] < cb_sorted_ratios[j - 1])
                {
                    f32 t = cb_sorted_ratios[j];
                    cb_sorted_ratios[j] = cb_sorted_ratios[j - 1];
                    cb_sorted_ratios[j - 1] = t;
                }
            }
        }
    }

    void cb_reset()
    {
        for (i32 i = 0; (i < 11); ++i)
        {
            i32 count = 0;
            for (i32 j = 0; (j < 4); ++j)
            {
                f32 c = cb_chords[i * 4 + j];
                cb_ratios[i * 4 + j] = semitones_to_ratio(c);
                if (c != 0.01 && c != 7.01 && c != 11.99 && c != 12.0) count = count + 1;
            }
            cb_note_count[i] = count;
        }
        cb_sort();
    }

    void cb_set_chord(f32 parameter) { hq_process(0, 0, parameter * 1.02); }

    i32 cb_compute_chord_inversion(f32 inversion_in)
    {
        i32 base = cb_chord_index() * 4;
        f32 inversion = inversion_in * 20.0;
        i32 inversion_integral = cast(inversion, i32);
        f32 inversion_fractional = inversion - cast(inversion_integral, f32);
        i32 num_rotations = inversion_integral / 4;
        i32 rotated_note = inversion_integral % 4;
        f32 kBaseGain = 0.25;
        i32 mask = 0;
        for (i32 i = 0; (i < 4); ++i)
        {
            f32 transposition = 0.25 * cast(1 << ((3 + inversion_integral - i) / 4), f32);
            i32 target_voice = (i - num_rotations + 5) % 5;
            i32 previous_voice = (target_voice - 1 + 5) % 5;
            if (i == rotated_note)
            {
                cb_out_ratios[target_voice] = cb_ratios[base + i] * transposition;
                cb_out_ratios[previous_voice] = cb_out_ratios[target_voice] * 2.0;
                cb_out_amplitudes[previous_voice] = kBaseGain * inversion_fractional;
                cb_out_amplitudes[target_voice] = kBaseGain * (1.0 - inversion_fractional);
            }
            else if (i < rotated_note)
            {
                cb_out_ratios[previous_voice] = cb_ratios[base + i] * transposition;
                cb_out_amplitudes[previous_voice] = kBaseGain;
            }
            else
            {
                cb_out_ratios[target_voice] = cb_ratios[base + i] * transposition;
                cb_out_amplitudes[target_voice] = kBaseGain;
            }
            if (i == 0)
            {
                if (i >= rotated_note) mask = mask | (1 << target_voice);
                if (i <= rotated_note) mask = mask | (1 << previous_voice);
            }
        }
        return mask;
    }
