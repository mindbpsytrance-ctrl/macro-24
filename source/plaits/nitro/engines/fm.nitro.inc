// plaits/dsp/engine/fm_engine.cc (Emilie Gillet, MIT): two-operator FM with feedback and a
// sub-oscillator, 4x oversampled (plaits/dsp/downsampler/4x_downsampler.h).
// OUT = carrier, AUX = sub-oscillator.

    u32 fm_carrier_phase = 0;
    u32 fm_modulator_phase = 0;
    u32 fm_sub_phase = 0;
    f32 fm_previous_carrier_frequency = 0.0;
    f32 fm_previous_modulator_frequency = 0.0;
    f32 fm_previous_amount = 0.0;
    f32 fm_previous_feedback = 0.0;
    f32 fm_previous_sample = 0.0;
    f32 fm_sub_fir = 0.0;
    f32 fm_carrier_fir = 0.0;

    void fm_init()
    {
        fm_carrier_phase = cast(0, u32);
        fm_modulator_phase = cast(0, u32);
        fm_sub_phase = cast(0, u32);
        fm_previous_carrier_frequency = a0;
        fm_previous_modulator_frequency = a0;
        fm_previous_amount = 0.0;
        fm_previous_feedback = 0.0;
        fm_previous_sample = 0.0;
        fm_sub_fir = 0.0;
        fm_carrier_fir = 0.0;
    }

    void fm_reset() { }

    void fm_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 note = p_note - 24.0;

        f32 r_index = p_harmonics * 128.0;
        i32 r_integral = cast(r_index, i32);
        f32 r_fractional = r_index - cast(r_integral, f32);
        f32 ra = lut_fm_frequency_quantizer[r_integral];
        f32 rb = lut_fm_frequency_quantizer[r_integral + 1];
        f32 ratio = ra + (rb - ra) * r_fractional;

        f32 modulator_note = note + ratio;
        f32 target_modulator_frequency = constrain(note_to_frequency(modulator_note), 0.0, 0.5);

        f32 hf_taming = constrain(1.0 - (modulator_note - 72.0) * 0.025, 0.0, 1.0);
        hf_taming = hf_taming * hf_taming;

        f32 fsize = cast(size, f32);
        f32 carrier_frequency = fm_previous_carrier_frequency;
        f32 carrier_frequency_inc = (note_to_frequency(note) - carrier_frequency) / fsize;
        f32 modulator_frequency = fm_previous_modulator_frequency;
        f32 modulator_frequency_inc = (target_modulator_frequency - modulator_frequency) / fsize;
        f32 amount = fm_previous_amount;
        f32 amount_inc = (2.0 * p_timbre * p_timbre * hf_taming - amount) / fsize;
        f32 feedback = fm_previous_feedback;
        f32 feedback_inc = (2.0 * p_morph - 1.0 - feedback) / fsize;

        f32 carrier_head = fm_carrier_fir;
        f32 carrier_tail = 0.0;
        f32 sub_head = fm_sub_fir;
        f32 sub_tail = 0.0;
        f32 previous_sample = fm_previous_sample;
        u32 carrier_phase = fm_carrier_phase;
        u32 modulator_phase = fm_modulator_phase;
        u32 sub_phase = fm_sub_phase;

        for (i32 i = 0; (i < size); ++i)
        {
            amount = amount + amount_inc;
            feedback = feedback + feedback_inc;
            f32 phase_feedback = feedback < 0.0 ? 0.5 * feedback * feedback : 0.0;
            carrier_frequency = carrier_frequency + carrier_frequency_inc;
            u32 carrier_increment = cast(4294967296.0 * carrier_frequency, u32);
            modulator_frequency = modulator_frequency + modulator_frequency_inc;
            f32 modf = modulator_frequency;

            for (i32 j = 0; (j < 4); ++j)
            {
                modulator_phase = modulator_phase + cast(4294967296.0 * modf * (1.0 + previous_sample * phase_feedback), u32);
                carrier_phase = carrier_phase + carrier_increment;
                sub_phase = sub_phase + ((carrier_increment >> 1) & cast(2147483647, u32));
                f32 modulator_fb = feedback > 0.0 ? 0.25 * feedback * feedback : 0.0;
                f32 modulator = sine_pm(modulator_phase, modulator_fb * previous_sample);
                f32 carrier = sine_pm(carrier_phase, amount * modulator);
                f32 sub = sine_pm(sub_phase, amount * carrier * 0.25);
                previous_sample = previous_sample + 0.05 * (carrier - previous_sample);
                carrier_head = carrier_head + carrier * lut_4x_downsampler_fir[3 - j];
                carrier_tail = carrier_tail + carrier * lut_4x_downsampler_fir[j];
                sub_head = sub_head + sub * lut_4x_downsampler_fir[3 - j];
                sub_tail = sub_tail + sub * lut_4x_downsampler_fir[j];
            }

            obuf[i] = carrier_head;
            carrier_head = carrier_tail;
            carrier_tail = 0.0;
            abuf[i] = sub_head;
            sub_head = sub_tail;
            sub_tail = 0.0;
        }

        fm_previous_carrier_frequency = carrier_frequency;
        fm_previous_modulator_frequency = modulator_frequency;
        fm_previous_amount = amount;
        fm_previous_feedback = feedback;
        fm_previous_sample = previous_sample;
        fm_carrier_fir = carrier_head;
        fm_sub_fir = sub_head;
        fm_carrier_phase = carrier_phase;
        fm_modulator_phase = modulator_phase;
        fm_sub_phase = sub_phase;
    }
