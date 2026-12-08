// plaits/dsp/speech/sam_speech_synth.cc (Emilie Gillet, MIT): SAM-style formants, three sines
// reset by a band-limited pulse. sam_render writes the excitation to temp and the voice to osc.

    // phonemes_[17 + guard][3 formants] of {frequency, amplitude}: (phoneme * 3 + formant) * 2.
    i32[108] sam_phonemes;
    f32[16] sam_formant_amplitude_lut;
    f32 sam_phase = 0.0;
    f32 sam_frequency = 0.0;
    f32 sam_pulse_next_sample = 0.0;
    f32 sam_pulse_lp = 0.0;
    u32[3] sam_formant_phase;
    i32 sam_consonant_samples = 0;
    f32 sam_consonant_index = 0.0;
    u32[3] sam_formant_frequency;
    f32[3] sam_formant_amplitude;

    void sam_init()
    {
        sam_phonemes = [60, 15, 90, 13, 200, 1, 40, 13, 114, 12, 139, 6, 33, 14, 155, 12, 209, 7, 22, 13, 189, 10, 247, 8, 51, 15, 99, 12, 195, 1, 29, 13, 65, 8, 180, 0, 13, 12, 103, 3, 182, 0, 20, 15, 114, 3, 213, 0, 13, 7, 164, 3, 222, 14, 13, 9, 121, 9, 254, 0, 40, 12, 112, 10, 114, 5, 24, 13, 54, 8, 157, 0, 33, 14, 155, 12, 166, 7, 36, 14, 83, 8, 249, 1, 40, 14, 114, 12, 139, 6, 13, 5, 58, 5, 182, 5, 13, 7, 164, 10, 222, 14, 13, 7, 164, 10, 222, 14];
        sam_formant_amplitude_lut = [0.03125, 0.03756299, 0.04515131, 0.05427259, 0.06523652,
            0.07841532, 0.09425646, 0.11329776, 0.1361857, 0.16369736,
            0.19676682, 0.23651683, 0.28429697, 0.34172946, 0.41076422,
            0.49374509];
        sam_phase = 0.0;
        sam_frequency = 0.0;
        sam_pulse_next_sample = 0.0;
        sam_pulse_lp = 0.0;
        for (i32 i = 0; (i < 3); ++i)
        {
            sam_formant_phase[i] = cast(0, u32);
        }
        sam_consonant_samples = 0;
        sam_consonant_index = 0.0;
    }

    void sam_interpolate_phoneme_data(f32 phoneme, f32 formant_shift_in)
    {
        i32 phoneme_integral = cast(phoneme, i32);
        f32 phoneme_fractional = phoneme - cast(phoneme_integral, f32);
        f32 formant_shift = 1.0 + formant_shift_in * 2.5;
        for (i32 i = 0; (i < 3); ++i)
        {
            i32 i1 = (phoneme_integral * 3 + i) * 2;
            i32 i2 = ((phoneme_integral + 1) * 3 + i) * 2;
            f32 f_1 = cast(sam_phonemes[i1], f32);
            f32 f_2 = cast(sam_phonemes[i2], f32);
            f32 f = f_1 + (f_2 - f_1) * phoneme_fractional;
            f = f * (8.0 * formant_shift * 4294967296.0 / sample_rate());
            sam_formant_frequency[i] = cast(f, u32);

            f32 a_1 = sam_formant_amplitude_lut[sam_phonemes[i1 + 1]];
            f32 a_2 = sam_formant_amplitude_lut[sam_phonemes[i2 + 1]];
            sam_formant_amplitude[i] = a_1 + (a_2 - a_1) * phoneme_fractional;
        }
    }

    void sam_render(bool consonant, f32 frequency_in, f32 vowel, f32 formant_shift, i32 size)
    {
        f32 frequency_target = frequency_in;
        if (frequency_target >= 0.0625)
        {
            frequency_target = 0.0625;
        }
        if (consonant)
        {
            sam_consonant_samples = cast(sample_rate() * 0.05, i32);
            i32 r = cast((vowel + 3.0 * frequency_target + 7.0 * formant_shift) * 8.0, i32);
            sam_consonant_index = cast(r % 8, f32);
        }
        sam_consonant_samples = sam_consonant_samples - (sam_consonant_samples < size ? sam_consonant_samples : size);

        f32 phoneme = sam_consonant_samples != 0 ? sam_consonant_index + 9.0 : vowel * 7.9999;   // (kSAMNumVowels - 1.0001f)
        sam_interpolate_phoneme_data(phoneme, formant_shift);

        f32 fm = sam_frequency;
        f32 fm_inc = (frequency_target - fm) / cast(size, f32);
        f32 pulse_next_sample = sam_pulse_next_sample;
        u32 ff0 = sam_formant_frequency[0];
        u32 ff1 = sam_formant_frequency[1];
        u32 ff2 = sam_formant_frequency[2];
        u32 ph0 = sam_formant_phase[0];
        u32 ph1 = sam_formant_phase[1];
        u32 ph2 = sam_formant_phase[2];
        f32 phase = sam_phase;
        f32 lp = sam_pulse_lp;

        for (i32 i = 0; (i < size); ++i)
        {
            f32 pulse_this_sample = pulse_next_sample;
            pulse_next_sample = 0.0;
            fm = fm + fm_inc;
            f32 frequency = fm;
            phase = phase + frequency;

            if (phase >= 1.0)
            {
                phase = phase - 1.0;
                f32 t = phase / frequency;
                ph0 = cast(t * cast(ff0, f32), u32);
                ph1 = cast(t * cast(ff1, f32), u32);
                ph2 = cast(t * cast(ff2, f32), u32);
                pulse_this_sample = pulse_this_sample - this_blep(t);
                pulse_next_sample = pulse_next_sample - next_blep(t);
            }
            else
            {
                ph0 = ph0 + ff0;
                ph1 = ph1 + ff1;
                ph2 = ph2 + ff2;
            }
            pulse_next_sample = pulse_next_sample + phase;

            f32 d = pulse_this_sample - 0.5 - lp;
            lp = lp + fmin(16.0 * frequency, 1.0) * d;
            temp[i] = d;

            f32 s = sine_raw(ph0) * sam_formant_amplitude[0];
            s = s + sine_raw(ph1) * sam_formant_amplitude[1];
            s = s + sine_raw(ph2) * sam_formant_amplitude[2];
            s = s * (1.0 - phase);
            osc[i] = s;
        }
        sam_frequency = fm;
        sam_pulse_next_sample = pulse_next_sample;
        sam_formant_phase[0] = ph0;
        sam_formant_phase[1] = ph1;
        sam_formant_phase[2] = ph2;
        sam_phase = phase;
        sam_pulse_lp = lp;
    }
