// plaits/dsp/speech/naive_speech_synth.cc (Emilie Gillet, MIT): an impulse train through five
// band-pass formant filters (Svf 0..4; Svf 5 colours the pulse; Oscillator 6).
// ns_render writes the excitation to abuf and the voice to obuf.

    // phonemes_[5][5 registers][5 formants] of {frequency, amplitude}:
    // ((phoneme * 5 + register) * 5 + formant) * 2.
    i32[250] ns_phonemes;
    i32 ns_click_duration = 0;

    void ns_init()
    {
        ns_phonemes = [74, 255, 83, 114, 97, 90, 98, 90, 100, 25, 75, 255, 84, 128, 100, 114, 101, 101, 103, 20, 76, 255, 85, 128, 100, 18, 102, 16, 104, 3, 79, 255, 85, 161, 101, 25, 104, 4, 110, 0, 79, 255, 85, 128, 101, 6, 106, 25, 110, 0, 67, 255, 91, 64, 98, 90, 101, 64, 102, 32, 67, 255, 92, 51, 99, 64, 103, 51, 105, 25, 69, 255, 93, 51, 100, 32, 102, 25, 103, 25, 67, 255, 91, 16, 100, 8, 103, 4, 110, 0, 65, 255, 95, 25, 101, 45, 105, 2, 110, 0, 59, 255, 92, 8, 99, 40, 102, 20, 104, 10, 61, 255, 94, 45, 101, 32, 103, 25, 105, 8, 60, 255, 93, 16, 101, 16, 104, 4, 105, 4, 65, 255, 92, 25, 100, 8, 105, 4, 110, 0, 60, 255, 96, 64, 101, 12, 106, 12, 110, 1, 67, 255, 78, 72, 98, 22, 99, 25, 101, 2, 67, 255, 79, 80, 99, 64, 101, 64, 102, 12, 68, 255, 79, 80, 100, 12, 102, 20, 103, 5, 69, 255, 79, 90, 101, 40, 104, 10, 110, 0, 69, 255, 79, 72, 101, 20, 106, 20, 110, 0, 65, 255, 74, 25, 98, 6, 100, 10, 101, 4, 65, 255, 74, 25, 100, 36, 101, 51, 103, 12, 66, 255, 75, 25, 100, 18, 102, 8, 104, 5, 63, 255, 77, 64, 99, 8, 104, 2, 110, 0, 63, 255, 77, 40, 100, 4, 106, 2, 110, 0];
        osc_init(6);
        ns_click_duration = 0;
        for (i32 i = 0; (i < 5); ++i)
        {
            svf_init(i);
        }
        svf_init(5);
        svf_set_g_q(5, tan_dirty(800.0 / sample_rate()), 0.5);
    }

    void ns_render(bool click, f32 frequency_in, f32 phoneme, f32 vocal_register, i32 size)
    {
        f32 frequency = frequency_in;
        if (click)
        {
            ns_click_duration = cast(sample_rate() * 0.05, i32);
        }
        ns_click_duration = ns_click_duration - (ns_click_duration < size ? ns_click_duration : size);
        if (ns_click_duration != 0)
        {
            frequency = frequency * 0.5;
        }

        osc_render(6, 0, frequency, 0.5, size);
        for (i32 i = 0; (i < size); ++i)
        {
            svf_tick(5, osc[i]);
            abuf[i] = svf_bp * 4.0;
        }

        f32 p = phoneme * 3.999;          // (kNaiveSpeechNumPhonemes - 1.001f)
        f32 r = vocal_register * 3.999;
        i32 p_integral = cast(p, i32);
        f32 p_fractional = p - cast(p_integral, f32);
        i32 r_integral = cast(r, i32);
        f32 r_fractional = r - cast(r_integral, f32);

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.0;
        }
        for (i32 k = 0; (k < 5); ++k)
        {
            i32 p0r0 = ((p_integral * 5 + r_integral) * 5 + k) * 2;
            i32 p0r1 = ((p_integral * 5 + r_integral + 1) * 5 + k) * 2;
            i32 p1r0 = (((p_integral + 1) * 5 + r_integral) * 5 + k) * 2;
            i32 p1r1 = (((p_integral + 1) * 5 + r_integral + 1) * 5 + k) * 2;

            // uint8 fields: the differences are int.
            f32 p0r_f = cast(ns_phonemes[p0r0], f32) + cast(ns_phonemes[p0r1] - ns_phonemes[p0r0], f32) * r_fractional;
            f32 p1r_f = cast(ns_phonemes[p1r0], f32) + cast(ns_phonemes[p1r1] - ns_phonemes[p1r0], f32) * r_fractional;
            f32 f = p0r_f + (p1r_f - p0r_f) * p_fractional;

            f32 p0r_a = cast(ns_phonemes[p0r0 + 1], f32) + cast(ns_phonemes[p0r1 + 1] - ns_phonemes[p0r0 + 1], f32) * r_fractional;
            f32 p1r_a = cast(ns_phonemes[p1r0 + 1], f32) + cast(ns_phonemes[p1r1 + 1] - ns_phonemes[p1r0 + 1], f32) * r_fractional;
            f32 a = (p0r_a + (p1r_a - p0r_a) * p_fractional) / 256.0;

            if (f >= 160.0)
            {
                f = 160.0;
            }
            f = a0 * semitones_to_ratio(f - 33.0);
            if ((ns_click_duration != 0) && (k == 0))
            {
                f = f * 0.5;
            }
            svf_set_g_q(k, tan_dirty(f), 20.0);
            for (i32 i = 0; (i < size); ++i)
            {
                svf_tick(k, abuf[i]);
                obuf[i] = obuf[i] + a * svf_bp;
            }
        }
    }
