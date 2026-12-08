// plaits/dsp/fm/ (Emilie Gillet, MIT): the DX7-style six-operator voice: dx_units.h, patch.h
// (fields read from the packed SysEx bytes, as Patch::Unpack decodes them), envelope.h, lfo.h,
// operator.h, voice.h. Two voices (v = 0, 1); envelopes e = v * 7 + operator, pitch at
// v * 7 + 6. Patches: index 0..31 in bank fm_bank (syx_bank_0..2), -1 = none.

@INCLUDE fm_algorithms.nitro.inc@

    // ---- dx_units.h ----
    const f32 kMinLFOFrequency = 0.005865;

    f32 pow2_fast_1(f32 x)
    {
        return bitcast(cast(8388608.0 * (127.0 + x), i32), f32);
    }
    f32 pow2_fast_2(f32 x_in)
    {
        f32 x = x_in;
        i32 x_integral = cast(x, i32);
        if (x < 0.0)
        {
            x_integral = x_integral - 1;
        }
        x = x - cast(x_integral, f32);
        f32 r = 1.0 + x * (0.6565 + x * 0.3435);
        return bitcast(bitcast(r, i32) + (x_integral << 23), f32);
    }
    f32 semitones_to_ratio_safe(f32 semitones_in)
    {
        f32 semitones = semitones_in;
        f32 scale = 1.0;
        while (semitones > 120.0)
        {
            semitones = semitones - 120.0;
            scale = scale * 1024.0;
        }
        while (semitones < -120.0)
        {
            semitones = semitones + 120.0;
            scale = scale * 0.0009765625;   // 1.0f / 1024.0f
        }
        return scale * semitones_to_ratio(semitones);
    }
    i32 fm_operator_level(i32 level)
    {
        i32 tlc = level;
        if (level < 20)
        {
            tlc = tlc < 15 ? (tlc * (36 - tlc)) >> 3 : 27 + tlc;
        }
        else
        {
            tlc = tlc + 28;
        }
        return tlc;
    }
    f32 fm_pitch_envelope_level(i32 level)
    {
        f32 l = (cast(level, f32) - 50.0) / 32.0;
        f32 tail = fmax(fabs(l + 0.02) - 1.0, 0.0);
        return l * (1.0 + tail * tail * 5.3056);
    }
    f32 fm_operator_envelope_increment(i32 rate)
    {
        i32 rate_scaled = (rate * 41) >> 6;
        i32 mantissa = 4 + (rate_scaled & 3);
        i32 exponent = 2 + (rate_scaled >> 2);
        return cast(mantissa << exponent, f32) / 16777216.0;
    }
    f32 fm_pitch_envelope_increment(i32 rate)
    {
        f32 r = cast(rate, f32) * 0.01;
        // 21.3f * 44100.0f, folded in float as C++ does.
        return (1.0 + 192.0 * r * (r * r * r * r + 0.3333)) / 939329.94;
    }
    f32 fm_lfo_frequency(i32 rate)
    {
        i32 rate_scaled = rate == 0 ? 1 : (rate * 165) >> 6;
        rate_scaled = rate_scaled * (rate_scaled < 160 ? 11 : (11 + ((rate_scaled - 160) >> 4)));
        return cast(rate_scaled, f32) * kMinLFOFrequency;
    }
    f32 fm_normalize_velocity(f32 velocity)
    {
        f32 index = velocity * 16.0;
        i32 integral = cast(index, i32);
        f32 fractional = index - cast(integral, f32);
        i32 next = integral + 1 > 16 ? 16 : integral + 1;   // upstream reads past the table at 1.0, weight 0
        f32 a = fm_lut_cube_root[integral];
        f32 b = fm_lut_cube_root[next];
        return 16.0 * (a + (b - a) * fractional - 0.918);
    }
    f32 fm_rate_scaling(f32 note, i32 rate_scaling)
    {
        return pow2_fast_1(cast(rate_scaling, f32) * (note * 0.33333 - 7.0) * 0.03125);
    }

    // ---- patch.h: Patch::Unpack's fields, read from the SysEx bytes ----
    i32 fm_bank = 0;

    i32 fm_byte(i32 patch, i32 offset)
    {
        i32 i = patch * 128 + offset;
        if (fm_bank == 1) return cast(syx_bank_1[i], i32);
        if (fm_bank == 2) return cast(syx_bank_2[i], i32);
        return cast(syx_bank_0[i], i32);
    }
    i32 fm_byte_99(i32 patch, i32 offset)
    {
        i32 v = fm_byte(patch, offset) & 127;
        return v < 99 ? v : 99;
    }
    i32 fm_op_rate(i32 p, i32 op, i32 j) { return fm_byte_99(p, op * 17 + j); }
    i32 fm_op_env_level(i32 p, i32 op, i32 j) { return fm_byte_99(p, op * 17 + 4 + j); }
    i32 fm_op_break_point(i32 p, i32 op) { return fm_byte_99(p, op * 17 + 8); }
    i32 fm_op_left_depth(i32 p, i32 op) { return fm_byte_99(p, op * 17 + 9); }
    i32 fm_op_right_depth(i32 p, i32 op) { return fm_byte_99(p, op * 17 + 10); }
    i32 fm_op_left_curve(i32 p, i32 op) { return fm_byte(p, op * 17 + 11) & 3; }
    i32 fm_op_right_curve(i32 p, i32 op) { return (fm_byte(p, op * 17 + 11) >> 2) & 3; }
    i32 fm_op_rate_scaling(i32 p, i32 op) { return fm_byte(p, op * 17 + 12) & 7; }
    i32 fm_op_amp_mod_sensitivity(i32 p, i32 op) { return fm_byte(p, op * 17 + 13) & 3; }
    i32 fm_op_velocity_sensitivity(i32 p, i32 op) { return (fm_byte(p, op * 17 + 13) >> 2) & 7; }
    i32 fm_op_level(i32 p, i32 op) { return fm_byte_99(p, op * 17 + 14); }
    i32 fm_op_mode(i32 p, i32 op) { return fm_byte(p, op * 17 + 15) & 1; }
    i32 fm_op_coarse(i32 p, i32 op) { return (fm_byte(p, op * 17 + 15) >> 1) & 31; }
    i32 fm_op_fine(i32 p, i32 op) { return fm_byte_99(p, op * 17 + 16); }
    i32 fm_op_detune(i32 p, i32 op)
    {
        i32 d = (fm_byte(p, op * 17 + 12) >> 3) & 15;
        return d < 14 ? d : 14;
    }
    i32 fm_pitch_rate(i32 p, i32 j) { return fm_byte_99(p, 102 + j); }
    i32 fm_pitch_level(i32 p, i32 j) { return fm_byte_99(p, 106 + j); }
    i32 fm_algorithm(i32 p) { return fm_byte(p, 110) & 31; }
    i32 fm_feedback(i32 p) { return fm_byte(p, 111) & 7; }
    i32 fm_reset_phase(i32 p) { return (fm_byte(p, 111) >> 3) & 1; }
    i32 fm_mod_rate(i32 p) { return fm_byte_99(p, 112); }
    i32 fm_mod_delay(i32 p) { return fm_byte_99(p, 113); }
    i32 fm_mod_pitch_depth(i32 p) { return fm_byte_99(p, 114); }
    i32 fm_mod_amp_depth(i32 p) { return fm_byte_99(p, 115); }
    i32 fm_mod_reset_phase(i32 p) { return fm_byte(p, 116) & 1; }
    i32 fm_mod_waveform(i32 p)
    {
        i32 w = (fm_byte(p, 116) >> 1) & 7;
        return w < 5 ? w : 5;
    }
    i32 fm_mod_pitch_sensitivity(i32 p) { return (fm_byte(p, 116) >> 4) & 7; }

    f32 fm_keyboard_scaling(f32 note, i32 p, i32 op)
    {
        f32 x = note - cast(fm_op_break_point(p, op), f32) - 15.0;
        i32 curve = x > 0.0 ? fm_op_right_curve(p, op) : fm_op_left_curve(p, op);
        f32 t = fabs(x);
        if ((curve == 1) || (curve == 2))
        {
            t = fmin(t * 0.010467, 1.0);
            t = t * t * t;
            t = t * 96.0;
        }
        if (curve < 2)
        {
            t = -t;
        }
        f32 depth = cast(x > 0.0 ? fm_op_right_depth(p, op) : fm_op_left_depth(p, op), f32);
        return t * depth * 0.02677;
    }
    f32 fm_frequency_ratio(i32 p, i32 op)
    {
        i32 mode = fm_op_mode(p, op);
        i32 fine = fm_op_fine(p, op);
        i32 coarse = fm_op_coarse(p, op);
        f32 detune = ((mode == 0) && (fine != 0)) ? 1.0 + 0.01 * cast(fine, f32) : 1.0;
        f32 base = mode == 0 ? fm_lut_coarse[coarse] : cast((coarse & 3) * 100 + fine, f32) * 0.39864;
        base = base + (cast(fm_op_detune(p, op), f32) - 7.0) * 0.015;
        return semitones_to_ratio_safe(base) * detune;
    }

    // ---- envelope.h: Envelope<4, reshape>, 14 instances ----
    i32[14] fe_stage;
    f32[14] fe_phase;
    f32[14] fe_start;
    f32[14] fe_scale;
    bool[14] fe_reshape;
    f32[56] fe_increment;
    f32[56] fe_level;

    void fe_init(i32 e, f32 scale, bool reshape)
    {
        fe_scale[e] = scale;
        fe_reshape[e] = reshape;
        fe_stage[e] = 3;
        fe_phase[e] = 1.0;
        fe_start[e] = 0.0;
        fe_increment[e * 4] = 0.001;
        fe_increment[e * 4 + 1] = 0.001;
        fe_increment[e * 4 + 2] = 0.001;
        fe_increment[e * 4 + 3] = 0.001;
        fe_level[e * 4] = 1.0;
        fe_level[e * 4 + 1] = 0.5;
        fe_level[e * 4 + 2] = 0.25;
        fe_level[e * 4 + 3] = 0.0;
    }

    f32 fe_value_at(i32 e, i32 stage, f32 phase_in, f32 start_level)
    {
        f32 phase = phase_in;
        f32 from = start_level == -100.0 ? fe_level[e * 4 + ((stage + 3) & 3)] : start_level;
        f32 to = fe_level[e * 4 + stage];
        if (fe_reshape[e] && (from < to))
        {
            from = fmax(6.7, from);
            to = fmax(6.7, to);
            phase = phase * ((2.5 - phase) * 0.666667);
        }
        return phase * (to - from) + from;
    }
    f32 fe_value(i32 e) { return fe_value_at(e, fe_stage[e], fe_phase[e], fe_start[e]); }

    // RenderAtSample for t <= gate_duration (no recursion in Nitro).
    f32 fe_render_at_sample_gated(i32 e, f32 t_in, f32 gate_duration)
    {
        f32 t = t_in;
        i32 stage = 0;
        while (stage < 3)
        {
            f32 stage_duration = 1.0 / fe_increment[e * 4 + stage];
            if (t < stage_duration)
            {
                break;
            }
            t = t - stage_duration;
            stage = stage + 1;
        }
        if (stage == 3)
        {
            t = t - gate_duration;
            if (t <= 0.0)
            {
                return fe_level[e * 4 + 2];
            }
            else if (t * fe_increment[e * 4 + 3] > 1.0)
            {
                return fe_level[e * 4 + 3];
            }
        }
        return fe_value_at(e, stage, t * fe_increment[e * 4 + stage], -100.0);
    }
    f32 fe_render_at_sample(i32 e, f32 t, f32 gate_duration)
    {
        if (t > gate_duration)
        {
            f32 phase = (t - gate_duration) * fe_increment[e * 4 + 3];
            return phase >= 1.0
                ? fe_level[e * 4 + 3]
                : fe_value_at(e, 3, phase, fe_render_at_sample_gated(e, gate_duration, gate_duration));
        }
        return fe_render_at_sample_gated(e, t, gate_duration);
    }
    f32 fe_render(i32 e, bool gate, f32 rate, f32 ad_scale, f32 release_scale)
    {
        if (gate)
        {
            if (fe_stage[e] == 3)
            {
                fe_start[e] = fe_value(e);
                fe_stage[e] = 0;
                fe_phase[e] = 0.0;
            }
        }
        else
        {
            if (fe_stage[e] != 3)
            {
                fe_start[e] = fe_value(e);
                fe_stage[e] = 3;
                fe_phase[e] = 0.0;
            }
        }
        i32 stage = fe_stage[e];
        fe_phase[e] = fe_phase[e] + fe_increment[e * 4 + stage] * rate * (stage == 3 ? release_scale : ad_scale);
        if (fe_phase[e] >= 1.0)
        {
            if (stage >= 2)
            {
                fe_phase[e] = 1.0;
            }
            else
            {
                fe_phase[e] = 0.0;
                fe_stage[e] = stage + 1;
            }
            fe_start[e] = -100.0;
        }
        return fe_value(e);
    }

    // OperatorEnvelope::Set
    void fe_set_operator(i32 e, i32 p, i32 op, i32 global_level)
    {
        for (i32 i = 0; (i < 4); ++i)
        {
            i32 level_scaled = fm_operator_level(fm_op_env_level(p, op, i));
            level_scaled = (level_scaled & -2) + global_level - 133;
            fe_level[e * 4 + i] = 0.125 * (level_scaled < 1 ? 0.5 : cast(level_scaled, f32));
        }
        for (i32 i = 0; (i < 4); ++i)
        {
            f32 increment = fm_operator_envelope_increment(fm_op_rate(p, op, i));
            f32 from = fe_level[e * 4 + ((i + 3) & 3)];
            f32 to = fe_level[e * 4 + i];
            if (from == to)
            {
                increment = increment * 0.6;
                if ((i == 0) && (fm_op_env_level(p, op, i) == 0))
                {
                    increment = increment * 20.0;
                }
            }
            else if (from < to)
            {
                from = fmax(6.7, from);
                to = fmax(6.7, to);
                if (from == to)
                {
                    increment = 1.0;
                }
                else
                {
                    increment = increment * (7.2 / (to - from));
                }
            }
            else
            {
                increment = increment * (1.0 / (from - to));
            }
            fe_increment[e * 4 + i] = increment * fe_scale[e];
        }
    }

    // PitchEnvelope::Set
    void fe_set_pitch(i32 e, i32 p)
    {
        for (i32 i = 0; (i < 4); ++i)
        {
            fe_level[e * 4 + i] = fm_pitch_envelope_level(fm_pitch_level(p, i));
        }
        for (i32 i = 0; (i < 4); ++i)
        {
            f32 from = fe_level[e * 4 + ((i + 3) & 3)];
            f32 to = fe_level[e * 4 + i];
            f32 increment = fm_pitch_envelope_increment(fm_pitch_rate(p, i));
            if (from != to)
            {
                increment = increment * (1.0 / fabs(from - to));
            }
            else if (i != 3)
            {
                increment = 0.2;
            }
            fe_increment[e * 4 + i] = increment * fe_scale[e];
        }
    }

    // ---- lfo.h: Lfo, 2 instances ----
    f32[2] fl_phase;
    f32[2] fl_frequency;
    f32[2] fl_delay_phase;
    f32[4] fl_delay_increment;
    f32[2] fl_value;
    f32[2] fl_random_value;
    f32[2] fl_one_hz;
    f32[2] fl_amp_mod_depth;
    f32[2] fl_pitch_mod_depth;
    i32[2] fl_waveform;
    bool[2] fl_reset_phase;
    i32[2] fl_phase_integral;

    void fl_init(i32 k, f32 sample_rate)
    {
        fl_phase[k] = 0.0;
        fl_frequency[k] = 0.1;
        fl_delay_phase[k] = 0.0;
        fl_delay_increment[k * 2] = 0.1;
        fl_delay_increment[k * 2 + 1] = 0.1;
        fl_random_value[k] = 0.0;
        fl_value[k] = 0.0;
        fl_one_hz[k] = 1.0 / sample_rate;
        fl_amp_mod_depth[k] = 0.0;
        fl_pitch_mod_depth[k] = 0.0;
        fl_waveform[k] = 0;
        fl_reset_phase[k] = false;
        fl_phase_integral[k] = 0;
    }
    void fl_set(i32 k, i32 p)
    {
        fl_frequency[k] = fm_lfo_frequency(fm_mod_rate(p)) * fl_one_hz[k];
        i32 delay = fm_mod_delay(p);
        if (delay == 0)
        {
            fl_delay_increment[k * 2] = 100000.0;
            fl_delay_increment[k * 2 + 1] = 100000.0;
        }
        else
        {
            i32 d = 99 - delay;
            d = (16 + (d & 15)) << (1 + (d >> 4));
            fl_delay_increment[k * 2] = cast(d, f32) * kMinLFOFrequency;
            i32 d2 = d & 65408;
            fl_delay_increment[k * 2 + 1] = cast(d2 > 128 ? d2 : 128, f32) * kMinLFOFrequency;
        }
        fl_delay_increment[k * 2] = fl_delay_increment[k * 2] * fl_one_hz[k];
        fl_delay_increment[k * 2 + 1] = fl_delay_increment[k * 2 + 1] * fl_one_hz[k];
        fl_waveform[k] = fm_mod_waveform(p);
        fl_reset_phase[k] = fm_mod_reset_phase(p) != 0;
        fl_amp_mod_depth[k] = cast(fm_mod_amp_depth(p), f32) * 0.01;
        fl_pitch_mod_depth[k] = cast(fm_mod_pitch_depth(p), f32) * 0.01
            * fm_lut_pitch_mod_sensitivity[fm_mod_pitch_sensitivity(p)];
    }
    void fl_reset(i32 k)
    {
        if (fl_reset_phase[k])
        {
            fl_phase[k] = 0.0;
        }
        fl_delay_phase[k] = 0.0;
    }
    f32 fl_compute_value(i32 k)
    {
        f32 phase = fl_phase[k];
        i32 w = fl_waveform[k];
        if (w == 0) return 2.0 * (phase < 0.5 ? 0.5 - phase : phase - 0.5);
        if (w == 1) return 1.0 - phase;
        if (w == 2) return phase;
        if (w == 3) return phase < 0.5 ? 0.0 : 1.0;
        if (w == 4) return 0.5 + 0.5 * sine(phase + 0.5);
        return fl_random_value[k];
    }
    void fl_step(i32 k, f32 scale)
    {
        fl_phase[k] = fl_phase[k] + scale * fl_frequency[k];
        if (fl_phase[k] >= 1.0)
        {
            fl_phase[k] = fl_phase[k] - 1.0;
            fl_random_value[k] = rng_float();
        }
        fl_value[k] = fl_compute_value(k);
        fl_delay_phase[k] = fl_delay_phase[k] + scale * fl_delay_increment[k * 2 + (fl_delay_phase[k] < 0.5 ? 0 : 1)];
        if (fl_delay_phase[k] >= 1.0)
        {
            fl_delay_phase[k] = 1.0;
        }
    }
    void fl_scrub(i32 k, f32 sample_in)
    {
        f32 sample = sample_in;
        f32 phase = sample * fl_frequency[k];
        i32 phase_integral = cast(phase, i32);
        fl_phase[k] = phase - cast(phase_integral, f32);
        if (phase_integral != fl_phase_integral[k])
        {
            fl_phase_integral[k] = phase_integral;
            fl_random_value[k] = rng_float();
        }
        fl_value[k] = fl_compute_value(k);
        fl_delay_phase[k] = sample * fl_delay_increment[k * 2];
        if (fl_delay_phase[k] > 0.5)
        {
            sample = sample - 0.5 / fl_delay_increment[k * 2];
            fl_delay_phase[k] = 0.5 + sample * fl_delay_increment[k * 2 + 1];
            if (fl_delay_phase[k] >= 1.0)
            {
                fl_delay_phase[k] = 1.0;
            }
        }
    }
    f32 fl_delay_ramp(i32 k)
    {
        return fl_delay_phase[k] < 0.5 ? 0.0 : (fl_delay_phase[k] - 0.5) * 2.0;
    }
    f32 fl_pitch_mod(i32 k) { return (fl_value[k] - 0.5) * fl_delay_ramp(k) * fl_pitch_mod_depth[k]; }
    f32 fl_amp_mod(i32 k) { return (1.0 - fl_value[k]) * fl_delay_ramp(k) * fl_amp_mod_depth[k]; }

    // ---- voice.h: Voice<6>, 2 instances; operator.h's RenderOperators ----
    f32 fv_sample_rate = 0.0;
    f32 fv_one_hz = 0.0;
    f32 fv_a0 = 0.0;
    bool[2] fv_gate;
    u32[12] fv_op_phase;
    f32[12] fv_op_amplitude;
    f32[2] fv_normalized_velocity;
    f32[2] fv_note;
    f32[12] fv_ratios;
    f32[12] fv_level_headroom;
    f32[12] fv_level;
    f32[4] fv_feedback_state;
    i32[2] fv_patch;
    bool[2] fv_dirty;
    f32[6] fv_f;
    f32[6] fv_a;
    // RenderOperators scratch
    u32[3] fo_frequency;
    u32[3] fo_phase;
    f32[3] fo_amplitude;
    f32[3] fo_amplitude_increment;
    // The voice's 4 buffers (temp, temp + size, temp + 2 size, temp + 2 size), base offsets in fm_temp.
    f32[144] fm_temp;
    i32[4] fv_buffer;

    // Parameters
    bool[2] fp_sustain;
    bool[2] fp_gate;
    f32[2] fp_note;
    f32[2] fp_velocity;
    f32[2] fp_brightness;
    f32[2] fp_envelope_control;
    f32[2] fp_pitch_mod;
    f32[2] fp_amp_mod;

    void fv_init(i32 v, f32 sample_rate)
    {
        fv_sample_rate = sample_rate;
        fv_one_hz = 1.0 / sample_rate;
        fv_a0 = 55.0 / sample_rate;
        f32 envelope_scale = 44100.0 * fv_one_hz;   // legacy sample rate
        for (i32 i = 0; (i < 6); ++i)
        {
            fv_op_phase[v * 6 + i] = cast(0, u32);
            fv_op_amplitude[v * 6 + i] = 0.0;
            fe_init(v * 7 + i, envelope_scale, true);
        }
        fe_init(v * 7 + 6, envelope_scale, false);
        fv_feedback_state[v * 2] = 0.0;
        fv_feedback_state[v * 2 + 1] = 0.0;
        fv_patch[v] = -1;
        fv_gate[v] = false;
        fv_note[v] = 48.0;
        fv_normalized_velocity[v] = 10.0;
        fv_dirty[v] = true;
    }

    bool fv_setup(i32 v)
    {
        if (!fv_dirty[v])
        {
            return false;
        }
        i32 p = fv_patch[v];
        fe_set_pitch(v * 7 + 6, p);
        for (i32 i = 0; (i < 6); ++i)
        {
            i32 level = fm_operator_level(fm_op_level(p, i));
            fe_set_operator(v * 7 + i, p, i, level);
            fv_level_headroom[v * 6 + i] = cast(127 - level, f32);
            f32 sign = fm_op_mode(p, i) == 0 ? 1.0 : -1.0;
            fv_ratios[v * 6 + i] = sign * fm_frequency_ratio(p, i);
        }
        fv_dirty[v] = false;
        return true;
    }

    void fo_render(i32 v, i32 first, i32 n, i32 modulation_source, bool additive, i32 fb_amount,
                   i32 input, i32 output, i32 size)
    {
        f32 previous_0 = 0.0;
        f32 previous_1 = 0.0;
        if (modulation_source >= 0)
        {
            previous_0 = fv_feedback_state[v * 2];
            previous_1 = fv_feedback_state[v * 2 + 1];
        }
        f32 scale = 1.0 / cast(size, f32);
        for (i32 i = 0; (i < n); ++i)
        {
            fo_frequency[i] = cast(fmin(fv_f[first + i], 0.5) * 4294967296.0, u32);
            fo_phase[i] = fv_op_phase[v * 6 + first + i];
            fo_amplitude[i] = fv_op_amplitude[v * 6 + first + i];
            fo_amplitude_increment[i] = (fmin(fv_a[first + i], 4.0) - fo_amplitude[i]) * scale;
        }
        f32 fb_scale = fb_amount != 0 ? cast(1 << fb_amount, f32) / 512.0 : 0.0;
        i32 in_base = fv_buffer[input];
        i32 out_base = fv_buffer[output];
        for (i32 s = 0; (s < size); ++s)
        {
            f32 pm = 0.0;
            if (modulation_source >= 0)
            {
                pm = (previous_0 + previous_1) * fb_scale;
            }
            else if (modulation_source == -2)
            {
                pm = fm_temp[in_base + s];
            }
            for (i32 i = 0; (i < n); ++i)
            {
                fo_phase[i] = fo_phase[i] + fo_frequency[i];
                pm = sine_pm(fo_phase[i], pm) * fo_amplitude[i];
                fo_amplitude[i] = fo_amplitude[i] + fo_amplitude_increment[i];
                if (i == modulation_source)
                {
                    previous_1 = previous_0;
                    previous_0 = pm;
                }
            }
            if (additive)
            {
                fm_temp[out_base + s] = fm_temp[out_base + s] + pm;
            }
            else
            {
                fm_temp[out_base + s] = pm;
            }
        }
        for (i32 i = 0; (i < n); ++i)
        {
            fv_op_phase[v * 6 + first + i] = fo_phase[i];
            fv_op_amplitude[v * 6 + first + i] = fo_amplitude[i];
        }
        if (modulation_source >= 0)
        {
            fv_feedback_state[v * 2] = previous_0;
            fv_feedback_state[v * 2 + 1] = previous_1;
        }
    }

    // Render(parameters, temp, size): into fm_temp[0 .. size), with fm_temp as the voice's
    // scratch buffers.
    void fv_render(i32 v, i32 size)
    {
        if (fv_setup(v))
        {
            return;
        }
        i32 p = fv_patch[v];
        fv_buffer[0] = 0;
        fv_buffer[1] = size;
        fv_buffer[2] = 2 * size;
        fv_buffer[3] = 2 * size;

        f32 envelope_control = fp_envelope_control[v];
        f32 envelope_rate = cast(size, f32);
        f32 ad_scale = pow2_fast_1((0.5 - envelope_control) * 8.0);
        f32 r_scale = pow2_fast_1(-fabs(envelope_control - 0.3) * 8.0);
        f32 gate_duration = 1.5 * fv_sample_rate;
        f32 envelope_sample = gate_duration * envelope_control;

        bool sustain = fp_sustain[v];
        bool gate = fp_gate[v];
        f32 pitch_envelope = sustain
            ? fe_render_at_sample(v * 7 + 6, envelope_sample, gate_duration)
            : fe_render(v * 7 + 6, gate, envelope_rate, ad_scale, r_scale);
        f32 pitch_mod = pitch_envelope + fp_pitch_mod[v];
        f32 f0 = fv_a0 * 0.25 * semitones_to_ratio_safe(fp_note[v] - 9.0 + pitch_mod * 12.0);

        bool note_on = gate && !fv_gate[v];
        fv_gate[v] = gate;
        if (note_on || sustain)
        {
            fv_normalized_velocity[v] = fm_normalize_velocity(fp_velocity[v]);
            fv_note[v] = fp_note[v];
        }
        if (note_on && (fm_reset_phase(p) != 0))
        {
            for (i32 i = 0; (i < 6); ++i)
            {
                fv_op_phase[v * 6 + i] = cast(0, u32);
            }
        }

        i32 algorithm = fm_algorithm(p);
        f32 note = fv_note[v];
        for (i32 i = 0; (i < 6); ++i)
        {
            f32 ratio = fv_ratios[v * 6 + i];
            fv_f[i] = ratio * (ratio < 0.0 ? -fv_one_hz : f0);

            f32 rate_scaling = fm_rate_scaling(note, fm_op_rate_scaling(p, i));
            f32 level = sustain
                ? fe_render_at_sample(v * 7 + i, envelope_sample, gate_duration)
                : fe_render(v * 7 + i, gate, envelope_rate * rate_scaling, ad_scale, r_scale);
            f32 kb_scaling = fm_keyboard_scaling(note, p, i);
            f32 velocity_scaling = fv_normalized_velocity[v] * cast(fm_op_velocity_sensitivity(p, i), f32);
            f32 brightness = fm_is_modulator[algorithm * 6 + i] != 0 ? (fp_brightness[v] - 0.5) * 32.0 : 0.0;

            level = level + 0.125 * fmin(kb_scaling + velocity_scaling + brightness, fv_level_headroom[v * 6 + i]);
            fv_level[v * 6 + i] = level;

            f32 sensitivity = fm_lut_amp_mod_sensitivity[fm_op_amp_mod_sensitivity(p, i)];
            f32 log_level_mod = sensitivity * fp_amp_mod[v] - 1.0;
            f32 level_mod = 1.0 - pow2_fast_2(6.4 * log_level_mod);
            fv_a[i] = pow2_fast_2(-14.0 + level * level_mod);
        }

        i32 feedback = fm_feedback(p);
        i32 i = 0;
        while (i < 6)
        {
            i32 c = algorithm * 6 + i;
            fo_render(v, i, fm_call_n[c], fm_call_source[c], fm_call_additive[c] != 0, feedback,
                      fm_call_input[c], fm_call_output[c], size);
            i = i + fm_call_n[c];
        }
    }
