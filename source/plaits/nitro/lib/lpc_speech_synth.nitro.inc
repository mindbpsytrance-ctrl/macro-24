// plaits/dsp/speech/lpc_speech_synth.cc and lpc_speech_synth_controller.cc (Emilie Gillet,
// MIT): a 10th-order LPC lattice at 8 kHz, its frames played from the word banks (or the
// vowel/consonant phonemes) and resampled with BLEPs. lpc_ctl_render writes the excitation to
// abuf and the voice to obuf. The banks are decoded at build time (gen_lpc_words.py):
// LPCSpeechSynthWordBank::Load only selects one.

@INCLUDE lpc_words.nitro.inc@

    // ---- LPCSpeechSynth ----
    f32 lpc_phase = 0.0;
    f32 lpc_frequency = 0.0125;
    f32 lpc_noise_energy = 0.0;
    f32 lpc_pulse_energy = 0.0;
    f32 lpc_next_sample = 0.0;
    i32 lpc_excitation_pulse_sample_index = 0;
    f32[10] lpc_k;
    f32[11] lpc_s;
    f32 lpc_out_excitation = 0.0;
    f32 lpc_out_output = 0.0;

    void lpc_synth_init()
    {
        lpc_phase = 0.0;
        lpc_frequency = 0.0125;
        lpc_noise_energy = 0.0;
        lpc_pulse_energy = 0.0;
        lpc_next_sample = 0.0;
        lpc_excitation_pulse_sample_index = 0;
        for (i32 i = 0; (i < 10); ++i)
        {
            lpc_k[i] = 0.0;
        }
        for (i32 i = 0; (i < 11); ++i)
        {
            lpc_s[i] = 0.0;
        }
    }

    // A frame's field: `bits` bits of word w of frame `frame`, from bit `shift`, sign-extended
    // when `signed`.
    i32 lpc_field(i32 frame, i32 w, i32 shift, i32 bits, bool signed)
    {
        i32 v = (lpc_frames[frame * 4 + w] >> shift) & ((1 << bits) - 1);
        if (signed && (v >= (1 << (bits - 1))))
        {
            v = v - (1 << bits);
        }
        return v;
    }

    f32 lpc_blend_coefficient(i32 a, i32 b, f32 scale, f32 blend)
    {
        f32 a_f = cast(a, f32) / scale;
        f32 b_f = cast(b, f32) / scale;
        return a_f + (b_f - a_f) * blend;
    }

    // PlayFrame(f1, f2, blend), frames given by their index in lpc_frames.
    void lpc_play_frames(i32 f1, i32 f2, f32 blend)
    {
        i32 period_1 = lpc_field(f1, 0, 8, 8, false);
        i32 period_2 = lpc_field(f2, 0, 8, 8, false);
        f32 frequency_1 = period_1 == 0 ? lpc_frequency : 1.0 / cast(period_1, f32);
        f32 frequency_2 = period_2 == 0 ? lpc_frequency : 1.0 / cast(period_2, f32);
        lpc_frequency = frequency_1 + (frequency_2 - frequency_1) * blend;

        f32 energy_1 = cast(lpc_field(f1, 0, 0, 8, false), f32) / 256.0;
        f32 energy_2 = cast(lpc_field(f2, 0, 0, 8, false), f32) / 256.0;
        f32 noise_energy_1 = period_1 == 0 ? energy_1 : 0.0;
        f32 noise_energy_2 = period_2 == 0 ? energy_2 : 0.0;
        lpc_noise_energy = noise_energy_1 + (noise_energy_2 - noise_energy_1) * blend;

        f32 pulse_energy_1 = period_1 != 0 ? energy_1 : 0.0;
        f32 pulse_energy_2 = period_2 != 0 ? energy_2 : 0.0;
        lpc_pulse_energy = pulse_energy_1 + (pulse_energy_2 - pulse_energy_1) * blend;

        lpc_k[0] = lpc_blend_coefficient(lpc_field(f1, 0, 16, 16, true), lpc_field(f2, 0, 16, 16, true), 32768.0, blend);
        lpc_k[1] = lpc_blend_coefficient(lpc_field(f1, 1, 0, 16, true), lpc_field(f2, 1, 0, 16, true), 32768.0, blend);
        lpc_k[2] = lpc_blend_coefficient(lpc_field(f1, 1, 16, 8, true), lpc_field(f2, 1, 16, 8, true), 128.0, blend);
        lpc_k[3] = lpc_blend_coefficient(lpc_field(f1, 1, 24, 8, true), lpc_field(f2, 1, 24, 8, true), 128.0, blend);
        lpc_k[4] = lpc_blend_coefficient(lpc_field(f1, 2, 0, 8, true), lpc_field(f2, 2, 0, 8, true), 128.0, blend);
        lpc_k[5] = lpc_blend_coefficient(lpc_field(f1, 2, 8, 8, true), lpc_field(f2, 2, 8, 8, true), 128.0, blend);
        lpc_k[6] = lpc_blend_coefficient(lpc_field(f1, 2, 16, 8, true), lpc_field(f2, 2, 16, 8, true), 128.0, blend);
        lpc_k[7] = lpc_blend_coefficient(lpc_field(f1, 2, 24, 8, true), lpc_field(f2, 2, 24, 8, true), 128.0, blend);
        lpc_k[8] = lpc_blend_coefficient(lpc_field(f1, 3, 0, 8, true), lpc_field(f2, 3, 0, 8, true), 128.0, blend);
        lpc_k[9] = lpc_blend_coefficient(lpc_field(f1, 3, 8, 8, true), lpc_field(f2, 3, 8, 8, true), 128.0, blend);
    }

    // PlayFrame(frames, frame, interpolate); `base` is the first frame of the table played.
    void lpc_play_frame(i32 base, f32 frame, bool interpolate)
    {
        i32 frame_integral = cast(frame, i32);
        f32 frame_fractional = frame - cast(frame_integral, f32);
        if (!interpolate)
        {
            frame_fractional = 0.0;
        }
        // frame + 1 can be one past the table: upstream reads whatever follows, with weight 0.
        i32 next = base + frame_integral + 1;
        if (next > kLpcPhonemeOffset + 15)
        {
            next = kLpcPhonemeOffset + 15;
        }
        lpc_play_frames(base + frame_integral, next, frame_fractional);
    }

    // Render(prosody_amount, pitch_shift, &excitation, &output, 1).
    void lpc_synth_render_one(f32 prosody_amount, f32 pitch_shift)
    {
        f32 base_f0 = 0.0125;   // kLPCSpeechSynthDefaultF0 / 8000.0f
        f32 d = lpc_frequency - base_f0;
        f32 f = constrain((base_f0 + d * prosody_amount) * pitch_shift, 0.0, 0.5);

        f32 next_sample = lpc_next_sample;
        lpc_phase = lpc_phase + f;
        f32 this_sample = next_sample;
        next_sample = 0.0;

        if (lpc_phase >= 1.0)
        {
            lpc_phase = lpc_phase - 1.0;
            f32 reset_time = lpc_phase / f;
            i32 reset_sample = cast(32.0 * reset_time, i32);
            f32 discontinuity = 0.0;
            if (lpc_excitation_pulse_sample_index < 640)
            {
                lpc_excitation_pulse_sample_index = lpc_excitation_pulse_sample_index - reset_sample;
                f32 s = cast(lut_lpc_excitation_pulse[lpc_excitation_pulse_sample_index], f32);
                discontinuity = s / 128.0 * lpc_pulse_energy;
            }
            this_sample = this_sample + -discontinuity * this_blep(reset_time);
            next_sample = next_sample + -discontinuity * next_blep(reset_time);
            lpc_excitation_pulse_sample_index = reset_sample;
        }

        // Random::GetSample() > 0: the top 16 bits as an int16.
        i32 noise = cast((rng_word() >> 16) & cast(65535, u32), i32);
        f32 e10 = ((noise > 0) && (noise < 32768)) ? lpc_noise_energy : -lpc_noise_energy;
        if (lpc_excitation_pulse_sample_index < 640)
        {
            f32 s = cast(lut_lpc_excitation_pulse[lpc_excitation_pulse_sample_index], f32);
            next_sample = next_sample + s / 128.0 * lpc_pulse_energy;
            lpc_excitation_pulse_sample_index = lpc_excitation_pulse_sample_index + 32;
        }
        e10 = e10 + this_sample;
        e10 = e10 * 1.5;

        f32 e9 = e10 - lpc_k[9] * lpc_s[9];
        f32 e8 = e9 - lpc_k[8] * lpc_s[8];
        f32 e7 = e8 - lpc_k[7] * lpc_s[7];
        f32 e6 = e7 - lpc_k[6] * lpc_s[6];
        f32 e5 = e6 - lpc_k[5] * lpc_s[5];
        f32 e4 = e5 - lpc_k[4] * lpc_s[4];
        f32 e3 = e4 - lpc_k[3] * lpc_s[3];
        f32 e2 = e3 - lpc_k[2] * lpc_s[2];
        f32 e1 = e2 - lpc_k[1] * lpc_s[1];
        f32 e0 = constrain(e1 - lpc_k[0] * lpc_s[0], -2.0, 2.0);

        lpc_s[9] = lpc_s[8] + lpc_k[8] * e8;
        lpc_s[8] = lpc_s[7] + lpc_k[7] * e7;
        lpc_s[7] = lpc_s[6] + lpc_k[6] * e6;
        lpc_s[6] = lpc_s[5] + lpc_k[5] * e5;
        lpc_s[5] = lpc_s[4] + lpc_k[4] * e4;
        lpc_s[4] = lpc_s[3] + lpc_k[3] * e3;
        lpc_s[3] = lpc_s[2] + lpc_k[2] * e2;
        lpc_s[2] = lpc_s[1] + lpc_k[1] * e1;
        lpc_s[1] = lpc_s[0] + lpc_k[0] * e0;
        lpc_s[0] = e0;

        lpc_out_excitation = e10;
        lpc_out_output = e0;
        lpc_next_sample = next_sample;
    }

    // ---- LPCSpeechSynthWordBank ----
    i32 lpc_loaded_bank = -1;
    i32 lpc_num_frames = 0;
    i32 lpc_num_words = 0;

    void lpc_word_bank_reset()
    {
        lpc_loaded_bank = -1;
        lpc_num_frames = 0;
        lpc_num_words = 0;
    }

    bool lpc_word_bank_load(i32 bank)
    {
        if ((bank == lpc_loaded_bank) || (bank >= kLpcNumBanks))
        {
            return false;
        }
        lpc_num_frames = lpc_bank_frames[bank];
        lpc_num_words = lpc_bank_words[bank];
        lpc_loaded_bank = bank;
        return true;
    }

    // ---- LPCSpeechSynthController ----
    f32 lpc_clock_phase = 0.0;
    f32[2] lpc_sample;
    f32[2] lpc_next_sample_2;
    f32 lpc_gain = 0.0;
    i32 lpc_playback_frame = -1;
    i32 lpc_last_playback_frame = -1;
    i32 lpc_remaining_frame_samples = 0;

    void lpc_ctl_init()
    {
        lpc_words_fill();
        lpc_word_bank_reset();
        lpc_clock_phase = 0.0;
        lpc_playback_frame = -1;
        lpc_last_playback_frame = -1;
        lpc_remaining_frame_samples = 0;
        lpc_sample[0] = 0.0;
        lpc_sample[1] = 0.0;
        lpc_next_sample_2[0] = 0.0;
        lpc_next_sample_2[1] = 0.0;
        lpc_gain = 0.0;
        lpc_synth_init();
    }

    void lpc_ctl_render(bool free_running, bool trigger, i32 bank, f32 frequency, f32 prosody_amount,
                        f32 speed, f32 address, f32 formant_shift, f32 gain, i32 size)
    {
        f32 rate_ratio = semitones_to_ratio((formant_shift - 0.5) * 36.0);
        f32 rate = rate_ratio / 6.0;
        // All utterances have been normalized for an average f0 of 100 Hz.
        f32 pitch_shift = frequency / (rate_ratio * 100.0 / corrected_sample_rate());
        f32 stretch = 0.0;
        if (formant_shift < 0.4)
        {
            stretch = (formant_shift - 0.4) * -45.0;
        }
        else if (formant_shift > 0.6)
        {
            stretch = (formant_shift - 0.6) * -45.0;
        }
        f32 time_stretch = semitones_to_ratio(-speed * 24.0 + stretch);

        if (bank != -1)
        {
            if (lpc_word_bank_load(bank))
            {
                lpc_playback_frame = -1;
                lpc_last_playback_frame = -1;
            }
        }

        i32 num_frames = bank == -1 ? 5 : lpc_num_frames;
        i32 base = bank == -1 ? kLpcPhonemeOffset : lpc_bank_offset[lpc_loaded_bank];

        if (trigger)
        {
            if (bank == -1)
            {
                // A pseudo-random consonant, played for the duration of a frame.
                i32 r = cast((address + 3.0 * formant_shift + 7.0 * frequency) * 8.0, i32);
                lpc_playback_frame = r % 10 + 5;
                lpc_last_playback_frame = lpc_playback_frame + 1;
            }
            else if (lpc_num_words == 0)
            {
                lpc_playback_frame = -1;
                lpc_last_playback_frame = -1;
            }
            else
            {
                i32 word = cast(address * cast(lpc_num_words, f32), i32);
                if (word >= lpc_num_words)
                {
                    word = lpc_num_words - 1;
                }
                lpc_playback_frame = lpc_word_boundaries[lpc_loaded_bank * 33 + word];
                lpc_last_playback_frame = lpc_word_boundaries[lpc_loaded_bank * 33 + word + 1] - 1;
            }
            lpc_remaining_frame_samples = 0;
        }

        if ((lpc_playback_frame == -1) && (lpc_remaining_frame_samples == 0))
        {
            lpc_play_frame(base, address * (cast(num_frames, f32) - 1.0001), true);
        }
        else
        {
            if (lpc_remaining_frame_samples == 0)
            {
                lpc_play_frame(base, cast(lpc_playback_frame, f32), false);
                lpc_remaining_frame_samples = cast(sample_rate() / 40.0 * time_stretch, i32);
                lpc_playback_frame = lpc_playback_frame + 1;
                if (lpc_playback_frame >= lpc_last_playback_frame)
                {
                    bool back_to_scan_mode = (bank == -1) || free_running;
                    lpc_playback_frame = back_to_scan_mode ? -1 : lpc_last_playback_frame;
                }
            }
            lpc_remaining_frame_samples = lpc_remaining_frame_samples
                - (size < lpc_remaining_frame_samples ? size : lpc_remaining_frame_samples);
        }

        f32 gm = lpc_gain;
        f32 gm_inc = (gain - gm) / cast(size, f32);
        for (i32 i = 0; (i < size); ++i)
        {
            f32 this_0 = lpc_next_sample_2[0];
            f32 this_1 = lpc_next_sample_2[1];
            lpc_next_sample_2[0] = 0.0;
            lpc_next_sample_2[1] = 0.0;

            lpc_clock_phase = lpc_clock_phase + rate;
            if (lpc_clock_phase >= 1.0)
            {
                lpc_clock_phase = lpc_clock_phase - 1.0;
                f32 reset_time = lpc_clock_phase / rate;
                lpc_synth_render_one(prosody_amount, pitch_shift);
                f32 discontinuity_0 = lpc_out_excitation - lpc_sample[0];
                f32 discontinuity_1 = lpc_out_output - lpc_sample[1];
                this_0 = this_0 + discontinuity_0 * this_blep(reset_time);
                lpc_next_sample_2[0] = lpc_next_sample_2[0] + discontinuity_0 * next_blep(reset_time);
                this_1 = this_1 + discontinuity_1 * this_blep(reset_time);
                lpc_next_sample_2[1] = lpc_next_sample_2[1] + discontinuity_1 * next_blep(reset_time);
                lpc_sample[0] = lpc_out_excitation;
                lpc_sample[1] = lpc_out_output;
            }
            lpc_next_sample_2[0] = lpc_next_sample_2[0] + lpc_sample[0];
            lpc_next_sample_2[1] = lpc_next_sample_2[1] + lpc_sample[1];
            gm = gm + gm_inc;
            abuf[i] = this_0 * gm;
            obuf[i] = this_1 * gm;
        }
        lpc_gain = gm;
    }
