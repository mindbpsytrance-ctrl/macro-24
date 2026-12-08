// plaits/dsp/drums/analog_snare_drum.h (Emilie Gillet, MIT): 808-style snare, one instance.
// SVF 0..4 are its mode resonators, SVF 5 its noise filter. asd_render writes obuf.

    i32 asd_pulse_remaining_samples = 0;
    f32 asd_pulse = 0.0;
    f32 asd_pulse_height = 0.0;
    f32 asd_pulse_lp = 0.0;
    f32 asd_noise_envelope = 0.0;
    f32 asd_sustain_gain = 0.0;
    f32[5] asd_osc_phase;
    f32[5] asd_mode_frequencies;
    f32[5] asd_f;
    f32[5] asd_gain;

    void asd_init()
    {
        asd_pulse_remaining_samples = 0;
        asd_pulse = 0.0;
        asd_pulse_height = 0.0;
        asd_pulse_lp = 0.0;
        asd_noise_envelope = 0.0;
        asd_sustain_gain = 0.0;
        for (i32 i = 0; (i < 5); ++i)
        {
            svf_init(i);
            asd_osc_phase[i] = 0.0;
        }
        svf_init(5);
        asd_mode_frequencies = [1.0, 2.0, 3.18, 4.16, 5.62];
    }

    void asd_render(bool sustain, bool trigger, f32 accent, f32 f0, f32 tone_in, f32 decay, f32 snappy_in, i32 size)
    {
        f32 tone = tone_in;
        f32 snappy = snappy_in;
        f32 decay_xt = decay * (1.0 + decay * (decay - 1.0));
        i32 kTriggerPulseDuration = cast(0.001 * sample_rate(), i32);
        f32 kPulseDecayTime = 0.0001 * sample_rate();
        f32 q = 2000.0 * semitones_to_ratio(decay_xt * 84.0);
        f32 noise_envelope_decay = 1.0 - 0.0017 * semitones_to_ratio(-decay * (50.0 + snappy * 10.0));
        f32 exciter_leak = snappy * (2.0 - snappy) * 0.1;

        snappy = constrain(snappy * 1.1 - 0.05, 0.0, 1.0);

        if (trigger)
        {
            asd_pulse_remaining_samples = kTriggerPulseDuration;
            asd_pulse_height = 3.0 + 7.0 * accent;
            asd_noise_envelope = 2.0;
        }

        for (i32 i = 0; (i < 5); ++i)
        {
            asd_f[i] = fmin(f0 * asd_mode_frequencies[i], 0.499);
            svf_set_g_q(i, tan_fast(asd_f[i]), 1.0 + asd_f[i] * (i == 0 ? q : q * 0.25));
        }

        if (tone < 0.666667)
        {
            tone = tone * 1.5;
            asd_gain[0] = 1.5 + (1.0 - tone) * (1.0 - tone) * 4.5;
            asd_gain[1] = 2.0 * tone + 0.15;
            for (i32 i = 2; (i < 5); ++i) asd_gain[i] = 0.0;
        }
        else
        {
            tone = (tone - 0.666667) * 3.0;
            asd_gain[0] = 1.5 - tone * 0.5;
            asd_gain[1] = 2.15 - tone * 0.7;
            for (i32 i = 2; (i < 5); ++i)
            {
                asd_gain[i] = tone;
                tone = tone * tone;
            }
        }

        f32 f_noise = constrain(f0 * 16.0, 0.0, 0.499);
        svf_set_g_q(5, tan_fast(f_noise), 1.0 + f_noise * 1.5);

        f32 sg = asd_sustain_gain;
        f32 sg_inc = (accent * decay - sg) / cast(size, f32);

        for (i32 n = 0; (n < size); ++n)
        {
            f32 pulse = 0.0;
            if (asd_pulse_remaining_samples != 0)
            {
                asd_pulse_remaining_samples = asd_pulse_remaining_samples - 1;
                pulse = asd_pulse_remaining_samples != 0 ? asd_pulse_height : asd_pulse_height - 1.0;
                asd_pulse = pulse;
            }
            else
            {
                asd_pulse = asd_pulse * (1.0 - 1.0 / kPulseDecayTime);
                pulse = asd_pulse;
            }
            sg = sg + sg_inc;
            f32 sustain_gain_value = sg;
            asd_pulse_lp = asd_pulse_lp + 0.75 * (pulse - asd_pulse_lp);

            f32 shell = 0.0;
            for (i32 i = 0; (i < 5); ++i)
            {
                f32 excitation = i == 0 ? (pulse - asd_pulse_lp) + 0.006 * pulse : 0.026 * pulse;
                f32 v = 0.0;
                if (sustain)
                {
                    f32 fo = asd_f[i] >= 0.5 ? 0.5 : asd_f[i];
                    asd_osc_phase[i] = asd_osc_phase[i] + fo;
                    if (asd_osc_phase[i] >= 1.0) asd_osc_phase[i] = asd_osc_phase[i] - 1.0;
                    v = sine_no_wrap(asd_osc_phase[i]) * sustain_gain_value * 0.25;
                }
                else
                {
                    svf_tick(i, excitation);
                    v = svf_bp + excitation * exciter_leak;
                }
                shell = shell + asd_gain[i] * v;
            }
            shell = soft_clip(shell);

            f32 noise = 2.0 * rng_float() - 1.0;
            if (noise < 0.0) noise = 0.0;
            asd_noise_envelope = asd_noise_envelope * noise_envelope_decay;
            noise = noise * ((sustain ? sustain_gain_value : asd_noise_envelope) * snappy * 2.0);   // *= : right side first
            svf_tick(5, noise);
            noise = svf_bp;
            obuf[n] = noise + shell * (1.0 - snappy);
        }
        asd_sustain_gain = sg;
    }
