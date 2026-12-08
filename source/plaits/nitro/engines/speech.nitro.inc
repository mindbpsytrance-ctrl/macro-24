// plaits/dsp/engine/speech_engine.cc (Emilie Gillet, MIT): naive formants, SAM and LPC
// speech, then the LPC word banks. sp_already_enveloped is the engine's already_enveloped.

@INCLUDE ../lib/oscillator.nitro.inc@
@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/hysteresis_quantizer.nitro.inc@
@INCLUDE ../lib/naive_speech_synth.nitro.inc@
@INCLUDE ../lib/sam_speech_synth.nitro.inc@
@INCLUDE ../lib/lpc_speech_synth.nitro.inc@

    f32 sp_prosody_amount = 0.0;
    f32 sp_speed = 0.0;
    bool sp_already_enveloped = false;

    void speech_init()
    {
        sam_init();
        ns_init();
        lpc_ctl_init();
        hq_init(2, 6, 0.1, false);   // LPC_SPEECH_SYNTH_NUM_WORD_BANKS + 1
        sp_prosody_amount = 0.0;
        sp_speed = 0.0;
    }

    void speech_reset()
    {
        lpc_word_bank_reset();
    }

    void speech_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 group = p_harmonics * 6.0;
        bool unpatched = (p_trigger & 2) != 0;
        bool rising = (p_trigger & 1) != 0;

        // Interpolates between the 3 models: naive, SAM, LPC.
        if (group <= 2.0)
        {
            sp_already_enveloped = false;
            f32 blend = group;
            if (group <= 1.0)
            {
                ns_render(p_trigger == 1, f0, p_morph, p_timbre, size);
            }
            else
            {
                lpc_ctl_render(unpatched, rising, -1, f0, 0.0, 0.0, p_morph, p_timbre, 1.0, size);
                blend = 2.0 - blend;
            }
            sam_render(p_trigger == 1, f0, p_morph, p_timbre, size);

            blend = blend * (blend * (3.0 - 2.0 * blend));
            blend = blend * (blend * (3.0 - 2.0 * blend));
            for (i32 i = 0; (i < size); ++i)
            {
                abuf[i] = abuf[i] + (temp[i] - abuf[i]) * blend;
                obuf[i] = obuf[i] + (osc[i] - obuf[i]) * blend;
            }
        }
        else
        {
            // Change phonemes/words for LPC.
            i32 word_bank = hq_process(2, 0, (group - 2.0) * 0.275) - 1;
            bool replay_prosody = (word_bank >= 0) && !unpatched;
            sp_already_enveloped = replay_prosody;
            lpc_ctl_render(unpatched, rising, word_bank, f0, sp_prosody_amount, sp_speed,
                           p_morph, p_timbre, replay_prosody ? p_accent : 1.0, size);
        }
    }
