// plaits/dsp/engine/chord_engine.cc (Emilie Gillet, MIT): five-voice chords, divide-down
// organ/string voices crossfading into wavetable voices. OUT = all, AUX = root voices x3.

@INCLUDE ../lib/chord_bank.nitro.inc@
@INCLUDE ../lib/string_synth_oscillator.nitro.inc@
@INCLUDE ../lib/wavetable_oscillator.nitro.inc@

    f32 ch_morph_lp = 0.0;
    f32 ch_timbre_lp = 0.0;
    f32[5] ch_fade_point;
    f32[48] ch_registrations;

    void chord_init()
    {
        for (i32 i = 0; (i < 5); ++i)
        {
            ss_init(i);
            wo_init(i);
        }
        cb_init();
        ch_morph_lp = 0.0;
        ch_timbre_lp = 0.0;
        ch_fade_point = [0.55, 0.47, 0.49, 0.51, 0.53];
        ch_registrations = [0.0, 1.0, 0.0, 0.0, 0.0, 0.0,
                            1.0, 0.0, 0.0, 0.0, 0.0, 0.0,
                            0.5, 0.0, 0.5, 0.0, 0.0, 0.0,
                            0.33, 0.0, 0.33, 0.0, 0.33, 0.0,
                            0.33, 0.0, 0.0, 0.33, 0.0, 0.33,
                            0.5, 0.0, 0.0, 0.0, 0.0, 0.5,
                            0.0, 0.5, 0.0, 0.0, 0.0, 0.5,
                            0.0, 0.1, 0.1, 0.0, 0.2, 0.6];
        // WAVE(bank, row, column) = (bank * 64 + row * 8 + column) * 132
        wo_waves = [(2 * 64 + 6 * 8 + 1) * 132, (2 * 64 + 6 * 8 + 6) * 132, (2 * 64 + 6 * 8 + 4) * 132,
                    (0 * 64 + 6 * 8 + 0) * 132, (0 * 64 + 6 * 8 + 1) * 132, (0 * 64 + 6 * 8 + 2) * 132,
                    (0 * 64 + 6 * 8 + 7) * 132, (2 * 64 + 4 * 8 + 7) * 132, (2 * 64 + 4 * 8 + 6) * 132,
                    (2 * 64 + 4 * 8 + 5) * 132, (2 * 64 + 4 * 8 + 4) * 132, (2 * 64 + 4 * 8 + 3) * 132,
                    (2 * 64 + 4 * 8 + 2) * 132, (2 * 64 + 4 * 8 + 1) * 132, (2 * 64 + 4 * 8 + 0) * 132, 0];
    }

    void chord_reset() { cb_reset(); }

    void chord_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        ch_morph_lp = ch_morph_lp + 0.1 * (p_morph - ch_morph_lp);
        ch_timbre_lp = ch_timbre_lp + 0.1 * (p_timbre - ch_timbre_lp);
        cb_set_chord(p_harmonics);

        f32 registration = fmax(1.0 - ch_morph_lp * 2.15, 0.0);
        registration = registration * (8.0 - 1.001);
        i32 registration_integral = cast(registration, i32);
        f32 registration_fractional = registration - cast(registration_integral, f32);
        for (i32 i = 0; (i < 6); ++i)
        {
            f32 a = ch_registrations[registration_integral * 6 + i];
            f32 b = ch_registrations[(registration_integral + 1) * 6 + i];
            ss_registration[i] = a + (b - a) * registration_fractional;
        }
        ss_registration[6] = 0.0;

        i32 aux_note_mask = cb_compute_chord_inversion(ch_timbre_lp);

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.0;
            abuf[i] = 0.0;
        }

        f32 f0 = note_to_frequency(p_note) * 0.998;
        f32 waveform = fmax((ch_morph_lp - 0.535) * 2.15, 0.0);

        for (i32 note = 0; (note < 5); ++note)
        {
            f32 wavetable_amount = constrain(50.0 * (ch_morph_lp - ch_fade_point[note]), 0.0, 1.0);
            f32 divide_down_amount = 1.0 - wavetable_amount;
            bool to_aux = ((1 << note) & aux_note_mask) != 0;
            f32 note_f0 = f0 * cb_out_ratios[note];
            f32 divide_down_gain = constrain(4.0 - note_f0 * 32.0, 0.0, 1.0);
            divide_down_amount = divide_down_amount * divide_down_gain;

            if (wavetable_amount != 0.0)
            {
                wo_render(note, note_f0 * 1.004, cb_out_amplitudes[note] * wavetable_amount, waveform, to_aux, size);
            }
            if (divide_down_amount != 0.0)
            {
                ss_render(note, note_f0, cb_out_amplitudes[note] * divide_down_amount, to_aux, size);
            }
        }

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = obuf[i] + abuf[i];
            abuf[i] = abuf[i] * 3.0;
        }
    }
