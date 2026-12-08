// plaits/dsp/drums/analog_bass_drum.h (Emilie Gillet, MIT): 808-style bridged-T kick, one
// instance; uses SVF 0 as its resonator. abd_render writes obuf.

    i32 abd_pulse_remaining_samples = 0;
    i32 abd_fm_pulse_remaining_samples = 0;
    f32 abd_pulse = 0.0;
    f32 abd_pulse_height = 0.0;
    f32 abd_pulse_lp = 0.0;
    f32 abd_fm_pulse_lp = 0.0;
    f32 abd_retrig_pulse = 0.0;
    f32 abd_lp_out = 0.0;
    f32 abd_tone_lp = 0.0;
    f32 abd_sustain_gain = 0.0;
    f32 abd_osc_phase = 0.0;

    void abd_init()
    {
        abd_pulse_remaining_samples = 0;
        abd_fm_pulse_remaining_samples = 0;
        abd_pulse = 0.0;
        abd_pulse_height = 0.0;
        abd_pulse_lp = 0.0;
        abd_fm_pulse_lp = 0.0;
        abd_retrig_pulse = 0.0;
        abd_lp_out = 0.0;
        abd_tone_lp = 0.0;
        abd_sustain_gain = 0.0;
        svf_init(0);
        abd_osc_phase = 0.0;
    }

    f32 diode(f32 x_in)
    {
        if (x_in >= 0.0) return x_in;
        f32 x = x_in * 2.0;
        return 0.7 * x / (1.0 + fabs(x));
    }

    void abd_render(bool sustain, bool trigger, f32 accent, f32 f0, f32 tone, f32 decay,
                    f32 attack_fm_amount, f32 self_fm_amount, i32 size)
    {
        i32 kTriggerPulseDuration = cast(0.001 * sample_rate(), i32);
        i32 kFMPulseDuration = cast(0.006 * sample_rate(), i32);
        f32 kPulseDecayTime = 0.0002 * sample_rate();
        f32 kPulseFilterTime = 0.0001 * sample_rate();
        f32 kRetrigPulseDuration = 0.05 * sample_rate();

        f32 scale = 0.001 / f0;
        f32 q = 1500.0 * semitones_to_ratio(decay * 80.0);
        f32 tone_f = fmin(4.0 * f0 * semitones_to_ratio(tone * 108.0), 1.0);
        f32 exciter_leak = 0.08 * (tone + 0.25);

        if (trigger)
        {
            abd_pulse_remaining_samples = kTriggerPulseDuration;
            abd_fm_pulse_remaining_samples = kFMPulseDuration;
            abd_pulse_height = 3.0 + 7.0 * accent;
            abd_lp_out = 0.0;
        }

        f32 sg = abd_sustain_gain;
        f32 sg_inc = (accent * decay - sg) / cast(size, f32);

        for (i32 i = 0; (i < size); ++i)
        {
            f32 pulse = 0.0;
            if (abd_pulse_remaining_samples != 0)
            {
                abd_pulse_remaining_samples = abd_pulse_remaining_samples - 1;
                pulse = abd_pulse_remaining_samples != 0 ? abd_pulse_height : abd_pulse_height - 1.0;
                abd_pulse = pulse;
            }
            else
            {
                abd_pulse = abd_pulse * (1.0 - 1.0 / kPulseDecayTime);
                pulse = abd_pulse;
            }
            if (sustain) pulse = 0.0;

            abd_pulse_lp = abd_pulse_lp + (1.0 / kPulseFilterTime) * (pulse - abd_pulse_lp);
            pulse = diode((pulse - abd_pulse_lp) + pulse * 0.044);

            f32 fm_pulse = 0.0;
            if (abd_fm_pulse_remaining_samples != 0)
            {
                abd_fm_pulse_remaining_samples = abd_fm_pulse_remaining_samples - 1;
                fm_pulse = 1.0;
                abd_retrig_pulse = abd_fm_pulse_remaining_samples != 0 ? 0.0 : -0.8;
            }
            else
            {
                abd_retrig_pulse = abd_retrig_pulse * (1.0 - 1.0 / kRetrigPulseDuration);
            }
            if (sustain) fm_pulse = 0.0;
            abd_fm_pulse_lp = abd_fm_pulse_lp + (1.0 / kPulseFilterTime) * (fm_pulse - abd_fm_pulse_lp);

            f32 punch = 0.7 + diode(10.0 * abd_lp_out - 1.0);
            f32 attack_fm = abd_fm_pulse_lp * 1.7 * attack_fm_amount;
            f32 self_fm = punch * 0.08 * self_fm_amount;
            f32 f = constrain(f0 * (1.0 + attack_fm + self_fm), 0.0, 0.4);

            f32 resonator_out = 0.0;
            if (sustain)
            {
                // SineOscillator::Next(f, amplitude, &sin, &cos)
                f32 fo = f >= 0.5 ? 0.5 : f;
                abd_osc_phase = abd_osc_phase + fo;
                if (abd_osc_phase >= 1.0) abd_osc_phase = abd_osc_phase - 1.0;
                sg = sg + sg_inc;
                resonator_out = sg * sine_no_wrap(abd_osc_phase);
                abd_lp_out = sg * sine_no_wrap(abd_osc_phase + 0.25);
            }
            else
            {
                svf_set_g_q(0, tan_dirty(f), 1.0 + q * f);
                svf_tick(0, (pulse - abd_retrig_pulse * 0.2) * scale);
                resonator_out = svf_bp;
                abd_lp_out = svf_lp;
            }
            abd_tone_lp = abd_tone_lp + tone_f * (pulse * exciter_leak + resonator_out - abd_tone_lp);
            obuf[i] = abd_tone_lp;
        }
        abd_sustain_gain = sg;
    }
