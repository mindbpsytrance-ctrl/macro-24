// plaits/dsp/voice.h / voice.cc (Emilie Gillet, MIT): the 24 engines, engine selection, trigger
// delay, decay and LPG envelopes (envelope.h), the channel post-processors (limiter,
// low-pass gate: stmlib/dsp/limiter.h, fx/low_pass_gate.h).
//
// One difference from upstream, on purpose: engines share filter and oscillator instances, so
// an engine is re-initialized (Init, then LoadUserData and Reset as upstream) each time it is
// selected; upstream keeps each engine's state from the last time it played. Rendering one
// engine from the start is the same.
//
// pv_render leaves OUT / AUX in obuf / abuf scaled as the module's 16-bit DAC words before
// rounding: Clip16(1 + int(x)) is the module's sample (note the inverting -32767 gain).

@INCLUDE ../engines/vavcf.nitro.inc@
@INCLUDE ../engines/pd.nitro.inc@
@INCLUDE ../engines/sixop.nitro.inc@
@INCLUDE ../engines/terrain.nitro.inc@
@INCLUDE ../engines/strmach.nitro.inc@
@INCLUDE ../engines/chiptune.nitro.inc@
@INCLUDE ../engines/va.nitro.inc@
@INCLUDE ../engines/waveshaping.nitro.inc@
@INCLUDE ../engines/fm.nitro.inc@
@INCLUDE ../engines/grain.nitro.inc@
@INCLUDE ../engines/additive.nitro.inc@
@INCLUDE ../engines/wavetable.nitro.inc@
@INCLUDE ../engines/chord.nitro.inc@
@INCLUDE ../engines/speech.nitro.inc@
@INCLUDE ../engines/swarm.nitro.inc@
@INCLUDE ../engines/noise.nitro.inc@
@INCLUDE ../engines/particle.nitro.inc@
@INCLUDE ../engines/string.nitro.inc@
@INCLUDE ../engines/modal.nitro.inc@
@INCLUDE ../engines/bd.nitro.inc@
@INCLUDE ../engines/sd.nitro.inc@
@INCLUDE ../engines/hh.nitro.inc@

    // Engine registration (Voice::Init): already enveloped, OUT gain, AUX gain (negative =
    // through the limiter).
    i32[24] pv_already_enveloped;
    f32[24] pv_out_gain;
    f32[24] pv_aux_gain;

    void pv_engine_init(i32 e)
    {
        if (e == 0) vavcf_init();
        else if (e == 1) pd_init();
        else if (e <= 4) { sixop_init(); sixop_load_user_data(e - 2); }
        else if (e == 5) terrain_init();
        else if (e == 6) strmach_init();
        else if (e == 7) chiptune_init();
        else if (e == 8) va_init();
        else if (e == 9) waveshaping_init();
        else if (e == 10) fm_init();
        else if (e == 11) grain_init();
        else if (e == 12) additive_init();
        else if (e == 13) wavetable_init();
        else if (e == 14) chord_init();
        else if (e == 15) speech_init();
        else if (e == 16) swarm_init();
        else if (e == 17) noise_init();
        else if (e == 18) particle_init();
        else if (e == 19) string_init();
        else if (e == 20) modal_init();
        else if (e == 21) bd_init();
        else if (e == 22) sd_init();
        else hh_init();
    }

    void pv_engine_reset(i32 e)
    {
        if (e == 0) vavcf_reset();
        else if (e == 1) pd_reset();
        else if (e <= 4) sixop_reset();
        else if (e == 5) terrain_reset();
        else if (e == 6) strmach_reset();
        else if (e == 7) chiptune_reset();
        else if (e == 8) va_reset();
        else if (e == 9) waveshaping_reset();
        else if (e == 10) fm_reset();
        else if (e == 11) grain_reset();
        else if (e == 12) additive_reset();
        else if (e == 13) wavetable_reset();
        else if (e == 14) chord_reset();
        else if (e == 15) speech_reset();
        else if (e == 16) swarm_reset();
        else if (e == 17) noise_reset();
        else if (e == 18) particle_reset();
        else if (e == 19) string_reset();
        else if (e == 20) modal_reset();
        else if (e == 21) bd_reset();
        else if (e == 22) sd_reset();
        else hh_reset();
    }

    void pv_engine_render(i32 e, f32 note, f32 timbre, f32 morph, f32 harmonics, f32 accent, i32 trigger, i32 size)
    {
        if (e == 0) vavcf_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 1) pd_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e <= 4) sixop_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 5) terrain_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 6) strmach_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 7) chiptune_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 8) va_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 9) waveshaping_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 10) fm_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 11) grain_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 12) additive_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 13) wavetable_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 14) chord_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 15) speech_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 16) swarm_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 17) noise_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 18) particle_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 19) string_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 20) modal_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 21) bd_render(note, timbre, morph, harmonics, accent, trigger, size);
        else if (e == 22) sd_render(note, timbre, morph, harmonics, accent, trigger, size);
        else hh_render(note, timbre, morph, harmonics, accent, trigger, size);
    }

    // ---- ChannelPostProcessor x 2 (0 = OUT, 1 = AUX); the LPG filters are Svf 8 and 9 ----
    f32[2] pp_limiter_peak;
    f32[2] pp_lpg_previous_gain;

    void pp_init(i32 k)
    {
        pp_lpg_previous_gain[k] = 0.0;
        svf_init(8 + k);
        pp_limiter_peak[k] = 0.5;
    }

    void pp_process(i32 k, f32 gain, bool bypass_lpg, f32 lpg_gain, f32 lpg_frequency, f32 lpg_hf_bleed, i32 size)
    {
        if (gain < 0.0)
        {
            f32 pre_gain = -gain;
            f32 peak = pp_limiter_peak[k];
            for (i32 i = 0; (i < size); ++i)
            {
                f32 s = (k == 0 ? obuf[i] : abuf[i]) * pre_gain;
                f32 error = fabs(s) - peak;
                peak = peak + (error > 0.0 ? 0.05 : 0.00002) * error;
                f32 g = peak <= 1.0 ? 1.0 : 1.0 / peak;
                f32 y = s * g * 0.8;
                if (k == 0) obuf[i] = y; else abuf[i] = y;
            }
            pp_limiter_peak[k] = peak;
        }
        f32 post_gain = (gain < 0.0 ? 1.0 : gain) * -32767.0;
        if (!bypass_lpg)
        {
            f32 target = post_gain * lpg_gain;
            f32 gm = pp_lpg_previous_gain[k];
            f32 gm_inc = (target - gm) / cast(size, f32);
            svf_set_g_q(8 + k, tan_dirty(lpg_frequency), 0.4);
            for (i32 i = 0; (i < size); ++i)
            {
                gm = gm + gm_inc;
                f32 s = (k == 0 ? obuf[i] : abuf[i]) * gm;
                svf_tick(8 + k, s);
                f32 lp = svf_lp;
                f32 y = lp + (s - lp) * lpg_hf_bleed;
                if (k == 0) obuf[i] = y; else abuf[i] = y;
            }
            pp_lpg_previous_gain[k] = gm;
        }
        else
        {
            for (i32 i = 0; (i < size); ++i)
            {
                if (k == 0) obuf[i] = obuf[i] * post_gain; else abuf[i] = abuf[i] * post_gain;
            }
        }
    }

    // ---- LPGEnvelope, DecayEnvelope ----
    f32 lpg_vactrol_state = 0.0;
    f32 lpg_gain = 1.0;
    f32 lpg_frequency = 0.5;
    f32 lpg_hf_bleed = 0.0;
    bool lpg_ramp_up = false;
    f32 decay_value = 0.0;

    void lpg_init()
    {
        lpg_vactrol_state = 0.0;
        lpg_gain = 1.0;
        lpg_frequency = 0.5;
        lpg_hf_bleed = 0.0;
        lpg_ramp_up = false;
    }
    void lpg_process_lp(f32 level, f32 short_decay, f32 decay_tail, f32 hf)
    {
        f32 vactrol_input = level;
        f32 vactrol_error = vactrol_input - lpg_vactrol_state;
        f32 vactrol_state_2 = lpg_vactrol_state * lpg_vactrol_state;
        f32 vactrol_state_4 = vactrol_state_2 * vactrol_state_2;
        f32 tail = 1.0 - lpg_vactrol_state;
        f32 tail_2 = tail * tail;
        f32 vactrol_coefficient = vactrol_error > 0.0 ? 0.6 : short_decay + (1.0 - vactrol_state_4) * decay_tail;
        lpg_vactrol_state = lpg_vactrol_state + vactrol_coefficient * vactrol_error;
        lpg_gain = lpg_vactrol_state;
        lpg_frequency = 0.003 + 0.3 * vactrol_state_4 + hf * 0.04;
        lpg_hf_bleed = (tail_2 + (1.0 - tail_2) * hf) * hf * hf;
    }
    void lpg_process_ping(f32 attack, f32 short_decay, f32 decay_tail, f32 hf)
    {
        if (lpg_ramp_up)
        {
            lpg_vactrol_state = lpg_vactrol_state + attack;
            if (lpg_vactrol_state >= 1.0)
            {
                lpg_vactrol_state = 1.0;
                lpg_ramp_up = false;
            }
        }
        lpg_process_lp(lpg_ramp_up ? lpg_vactrol_state : 0.0, short_decay, decay_tail, hf);
    }

    // ---- Voice ----
    i32 pv_previous_engine_index = -1;
    f32 pv_engine_cv = 0.0;
    f32 pv_previous_note = 0.0;
    bool pv_trigger_state = false;
    f32[8] pv_trigger_delay_line;
    i32 pv_trigger_delay_write_ptr = 0;
    i32 pv_engine_index = 0;      // the engine playing (read by the device)

    void pv_init()
    {
        pv_already_enveloped = [0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1];
        pv_out_gain = [1.0, 0.7, 1.0, 1.0, 1.0, 0.7, 0.8, 0.5, 0.8, 0.7, 0.6, 0.7, 0.8, 0.6, 0.8, -0.7,
                       -3.0, -1.0, -2.0, -1.0, -1.0, 0.8, 0.8, 0.8];
        pv_aux_gain = [1.0, 0.7, 1.0, 1.0, 1.0, 0.7, 0.8, 0.5, 0.8, 0.6, 0.6, 0.6, 0.8, 0.6, 0.8, 0.8,
                       1.0, -1.0, 1.0, 0.8, 0.8, 0.8, 0.8, 0.8];
        hq_init(4, 24, 0.05, true);
        pv_previous_engine_index = -1;
        pv_engine_cv = 0.0;
        pp_init(0);
        pp_init(1);
        decay_value = 0.0;
        lpg_init();
        pv_trigger_state = false;
        pv_previous_note = 0.0;
        for (i32 i = 0; (i < 8); ++i)
        {
            pv_trigger_delay_line[i] = 0.0;
        }
        pv_trigger_delay_write_ptr = 0;
    }

    f32 pv_apply_modulations(f32 base_value, f32 modulation_amount_in, bool use_external_modulation,
                             f32 external_modulation, bool use_internal_envelope, f32 envelope,
                             f32 default_internal_modulation, f32 minimum_value, f32 maximum_value)
    {
        f32 modulation_amount = modulation_amount_in * fmax(fabs(modulation_amount_in) - 0.05, 0.05);
        modulation_amount = modulation_amount * 1.05;
        f32 modulation = use_external_modulation
            ? external_modulation
            : (use_internal_envelope ? envelope : default_internal_modulation);
        return constrain(base_value + modulation_amount * modulation, minimum_value, maximum_value);
    }

    // Voice::Render. Patch: note .. lpg_colour; Modulations: m_* and the *_patched flags.
    // accent_override >= 0 replaces the accent (0.8 unless LEVEL is patched): not upstream.
    void pv_render(f32 patch_note, f32 patch_harmonics, f32 patch_timbre, f32 patch_morph,
                   f32 fm_amount, f32 timbre_amount, f32 morph_amount, i32 patch_engine,
                   f32 patch_decay, f32 lpg_colour,
                   f32 m_engine, f32 m_note, f32 m_frequency, f32 m_harmonics, f32 m_timbre,
                   f32 m_morph, f32 m_trigger, f32 m_level,
                   bool frequency_patched, bool timbre_patched, bool morph_patched,
                   bool trigger_patched, bool level_patched, f32 accent_override, i32 size)
    {
        pv_trigger_delay_line[pv_trigger_delay_write_ptr] = m_trigger;
        pv_trigger_delay_write_ptr = (pv_trigger_delay_write_ptr + 7) % 8;
        f32 trigger_value = pv_trigger_delay_line[(pv_trigger_delay_write_ptr + 5) % 8];   // kTriggerDelay

        bool previous_trigger_state = pv_trigger_state;
        if (!previous_trigger_state)
        {
            if (trigger_value > 0.3)
            {
                pv_trigger_state = true;
                if (!level_patched)
                {
                    lpg_ramp_up = true;
                }
                decay_value = 1.0;
                pv_engine_cv = m_engine;
            }
        }
        else
        {
            if (trigger_value < 0.1)
            {
                pv_trigger_state = false;
            }
        }
        if (!trigger_patched)
        {
            pv_engine_cv = m_engine;
        }

        i32 engine_index = hq_process(4, patch_engine, pv_engine_cv);
        if (engine_index != pv_previous_engine_index)
        {
            pv_engine_init(engine_index);
            pv_engine_reset(engine_index);
            pp_limiter_peak[0] = 0.5;     // out_post_processor_.Reset()
            pv_previous_engine_index = engine_index;
        }
        pv_engine_index = engine_index;

        bool rising_edge = pv_trigger_state && !previous_trigger_state;
        f32 note = (m_note + pv_previous_note) * 0.5;
        pv_previous_note = m_note;

        i32 trigger = 2;   // TRIGGER_UNPATCHED
        if (trigger_patched)
        {
            trigger = (rising_edge ? 1 : 0) + (pv_trigger_state ? 4 : 0);
        }

        f32 fblock = cast(block_size, f32);   // kBlockSize
        f32 short_decay = (200.0 * fblock) / sample_rate() * semitones_to_ratio(-96.0 * patch_decay);
        decay_value = decay_value * (1.0 - short_decay * 2.0);

        f32 compressed_level = constrain(1.3 * m_level / (0.3 + fabs(m_level)), 0.0, 1.0);
        f32 accent = level_patched ? compressed_level : 0.8;
        if (accent_override >= 0.0)
        {
            accent = accent_override;   // the device's velocity (not upstream)
        }
        bool use_internal_envelope = trigger_patched;
        f32 harmonics = constrain(patch_harmonics + m_harmonics, 0.0, 1.0);

        f32 internal_envelope_amplitude = 1.0;
        f32 internal_envelope_amplitude_timbre = 1.0;
        if (engine_index == 15)
        {
            internal_envelope_amplitude = constrain(2.0 - harmonics * 6.0, 0.0, 1.0);
            sp_prosody_amount = (!trigger_patched || frequency_patched) ? 0.0 : fm_amount;
            sp_speed = (!trigger_patched || morph_patched) ? 0.0 : morph_amount;
        }
        else if (engine_index == 7)
        {
            if (trigger_patched && !timbre_patched)
            {
                internal_envelope_amplitude_timbre = 0.0;
                ct_envelope_shape = timbre_amount;
            }
            else
            {
                ct_envelope_shape = 2.0;   // NO_ENVELOPE
            }
        }

        f32 d = decay_value;
        f32 p_note = pv_apply_modulations(patch_note + note, fm_amount, frequency_patched, m_frequency,
            use_internal_envelope, internal_envelope_amplitude * d * d * 48.0, 1.0, -119.0, 120.0);
        f32 p_timbre = pv_apply_modulations(patch_timbre, timbre_amount, timbre_patched, m_timbre,
            use_internal_envelope, internal_envelope_amplitude_timbre * d, 0.0, 0.0, 1.0);
        f32 p_morph = pv_apply_modulations(patch_morph, morph_amount, morph_patched, m_morph,
            use_internal_envelope, internal_envelope_amplitude * d, 0.0, 0.0, 1.0);

        pv_engine_render(engine_index, p_note, p_timbre, p_morph, harmonics, accent, trigger, size);
        bool already_enveloped = pv_already_enveloped[engine_index] != 0;
        if (engine_index == 15) already_enveloped = sp_already_enveloped;
        if (engine_index == 7) already_enveloped = ct_already_enveloped;

        bool lpg_bypass = already_enveloped || (!level_patched && !trigger_patched);
        if (!lpg_bypass)
        {
            f32 hf = lpg_colour;
            f32 decay_tail = (20.0 * fblock) / sample_rate() * semitones_to_ratio(-72.0 * patch_decay + 12.0 * hf) - short_decay;
            if (level_patched)
            {
                lpg_process_lp(compressed_level, short_decay, decay_tail, hf);
            }
            else
            {
                f32 attack = note_to_frequency(p_note) * fblock * 2.0;
                lpg_process_ping(attack, short_decay, decay_tail, hf);
            }
        }
        else
        {
            lpg_init();
        }

        pp_process(0, pv_out_gain[engine_index], lpg_bypass, lpg_gain, lpg_frequency, lpg_hf_bleed, size);
        pp_process(1, pv_aux_gain[engine_index], lpg_bypass, lpg_gain, lpg_frequency, lpg_hf_bleed, size);
    }
