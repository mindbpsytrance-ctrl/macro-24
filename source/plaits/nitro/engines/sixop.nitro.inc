// plaits/dsp/engine2/six_op_engine.cc (Emilie Gillet, MIT): two six-operator FM voices
// (fm_six_op), patches from one of three DX7 banks, rendered staggered: each block renders
// one voice for two blocks. sixop_load_user_data(bank) is LoadUserData with the factory bank.

@INCLUDE ../lib/hysteresis_quantizer.nitro.inc@
@INCLUDE ../lib/fm_six_op.nitro.inc@

    i32 six_active_voice = 1;
    i32 six_rendered_voice = 0;
    f32[48] six_acc;

    void sixop_init()
    {
        fm_algorithms_fill();
        hq_init(3, 32, 0.005, false);
        for (i32 v = 0; (v < 2); ++v)
        {
            fv_init(v, corrected_sample_rate());
            fl_init(v, corrected_sample_rate());
            fp_sustain[v] = false;
            fp_gate[v] = false;
            fp_note[v] = 48.0;
            fp_velocity[v] = 0.5;
            fp_brightness[v] = 0.5;
            fp_envelope_control[v] = 0.5;
            fp_pitch_mod[v] = 0.0;
            fp_amp_mod[v] = 0.0;
        }
        for (i32 i = 0; (i < 48); ++i)
        {
            six_acc[i] = 0.0;
        }
        six_active_voice = 1;
        six_rendered_voice = 0;
    }

    void sixop_reset() { }

    void sixop_load_user_data(i32 bank)
    {
        fm_bank = bank;
        // FMVoice::UnloadPatch. The voice itself keeps its patch pointer (and its dirty flag);
        // LoadPatch only calls SetPatch when the FMVoice's patch changes.
        fv_patch_fmvoice[0] = -1;
        fv_patch_fmvoice[1] = -1;
    }

    // FMVoice
    i32[2] fv_patch_fmvoice;

    void fmvoice_load_patch(i32 v, i32 patch)
    {
        if (patch == fv_patch_fmvoice[v])
        {
            return;
        }
        fv_patch_fmvoice[v] = patch;
        fv_patch[v] = patch;    // Voice::SetPatch
        fv_dirty[v] = true;
        fl_set(v, patch);
    }
    void fmvoice_set_modulations(i32 v, i32 lfo)
    {
        fp_pitch_mod[v] = fl_pitch_mod(lfo);
        fp_amp_mod[v] = fl_amp_mod(lfo);
    }

    void sixop_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        i32 patch_index = hq_process(3, 0, p_harmonics * 1.02);

        if ((p_trigger & 2) != 0)
        {
            f32 t = p_morph;
            fl_scrub(0, 2.0 * corrected_sample_rate() * t);
            for (i32 i = 0; (i < 2); ++i)
            {
                fmvoice_load_patch(i, patch_index);
                fp_sustain[i] = i == 0;
                fp_gate[i] = false;
                fp_note[i] = p_note;
                fp_velocity[i] = p_accent;
                fp_brightness[i] = p_timbre;
                fp_envelope_control[i] = t;
                fmvoice_set_modulations(i, 0);
            }
        }
        else
        {
            if ((p_trigger & 1) != 0)
            {
                six_active_voice = (six_active_voice + 1) % 2;
                fmvoice_load_patch(six_active_voice, patch_index);
                fl_reset(six_active_voice);
            }
            i32 a = six_active_voice;
            fp_note[a] = p_note;
            fp_velocity[a] = p_accent;
            fp_envelope_control[a] = p_morph;
            fl_step(a, cast(size, f32));
            for (i32 i = 0; (i < 2); ++i)
            {
                fp_brightness[i] = p_timbre;
                fp_sustain[i] = false;
                fp_gate[i] = ((p_trigger & 4) != 0) && (i == a);
                if (fv_patch_fmvoice[i] != fv_patch_fmvoice[a])
                {
                    fl_step(i, cast(size, f32));
                    fmvoice_set_modulations(i, i);
                }
                else
                {
                    fmvoice_set_modulations(i, a);
                }
            }
        }

        // Staggered rendering.
        for (i32 i = 0; (i < size); ++i)
        {
            fm_temp[i] = six_acc[i];
            fm_temp[size + i] = 0.0;
        }
        six_rendered_voice = (six_rendered_voice + 1) % 2;
        if (fv_patch_fmvoice[six_rendered_voice] != -1)
        {
            fv_render(six_rendered_voice, 2 * size);
        }
        for (i32 i = 0; (i < size); ++i)
        {
            f32 s = soft_clip(fm_temp[i] * 0.25);
            obuf[i] = s;
            abuf[i] = s;
            six_acc[i] = fm_temp[size + i];
        }
    }
