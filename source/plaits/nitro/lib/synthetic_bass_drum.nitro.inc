// plaits/dsp/drums/synthetic_bass_drum.h (Emilie Gillet, MIT): 909-style kick, one instance;
// SVF 1 is its click filter. sbd_render writes abuf.

    f32 sbd_f0 = 0.0;
    f32 sbd_phase = 0.0;
    f32 sbd_phase_noise = 0.0;
    f32 sbd_fm = 0.0;
    f32 sbd_fm_lp = 0.0;
    f32 sbd_body_env = 0.0;
    f32 sbd_body_env_lp = 0.0;
    f32 sbd_transient_env = 0.0;
    f32 sbd_transient_env_lp = 0.0;
    f32 sbd_sustain_gain = 0.0;
    f32 sbd_tone_lp = 0.0;
    i32 sbd_body_env_pulse_width = 0;
    i32 sbd_fm_pulse_width = 0;
    f32 sbd_click_lp = 0.0;
    f32 sbd_click_hp = 0.0;
    f32 sbd_noise_lp = 0.0;
    f32 sbd_noise_hp = 0.0;

    void sbd_init()
    {
        sbd_phase = 0.0;
        sbd_phase_noise = 0.0;
        sbd_f0 = 0.0;
        sbd_fm = 0.0;
        sbd_fm_lp = 0.0;
        sbd_body_env_lp = 0.0;
        sbd_body_env = 0.0;
        sbd_body_env_pulse_width = 0;
        sbd_fm_pulse_width = 0;
        sbd_tone_lp = 0.0;
        sbd_sustain_gain = 0.0;
        sbd_transient_env = 0.0;      // not reset upstream: zero (static) memory
        sbd_transient_env_lp = 0.0;
        sbd_click_lp = 0.0;
        sbd_click_hp = 0.0;
        svf_init(1);
        svf_set_g_q(1, tan_fast(5000.0 / sample_rate()), 2.0);
        sbd_noise_lp = 0.0;
        sbd_noise_hp = 0.0;
    }

    f32 sbd_distorted_sine(f32 phase_in, f32 phase_noise, f32 dirtiness)
    {
        f32 phase = phase_in + phase_noise * dirtiness;
        i32 phase_integral = cast(phase, i32);
        phase = phase - cast(phase_integral, f32);
        f32 triangle = (phase < 0.5 ? phase : 1.0 - phase) * 4.0 - 1.0;
        f32 s = 2.0 * triangle / (1.0 + fabs(triangle));
        f32 clean_sine = sine(phase + 0.75);
        return s + (1.0 - dirtiness) * (clean_sine - s);
    }

    f32 sbd_transistor_vca(f32 s_in, f32 gain)
    {
        f32 s = (s_in - 0.6) * gain;
        return 3.0 * s / (2.0 + fabs(s)) + gain * 0.3;
    }

    void sbd_render(bool sustain, bool trigger, f32 accent, f32 f0, f32 tone, f32 decay_in,
                    f32 dirtiness_in, f32 fm_envelope_amount, f32 fm_envelope_decay_in, i32 size)
    {
        f32 decay = decay_in * decay_in;
        f32 fm_envelope_decay = fm_envelope_decay_in * fm_envelope_decay_in;
        f32 fsize = cast(size, f32);
        f32 f0m = sbd_f0;
        f32 f0_inc = (f0 - f0m) / fsize;
        f32 dirtiness = dirtiness_in * fmax(1.0 - 8.0 * f0, 0.0);

        f32 fm_decay = 1.0 - 1.0 / (0.008 * (1.0 + fm_envelope_decay * 4.0) * sample_rate());
        f32 body_env_decay = 1.0 - 1.0 / (0.02 * sample_rate()) * semitones_to_ratio(-decay * 60.0);
        f32 transient_env_decay = 1.0 - 1.0 / (0.005 * sample_rate());
        f32 tone_f = fmin(4.0 * f0 * semitones_to_ratio(tone * 108.0), 1.0);
        f32 transient_level = tone;

        if (trigger)
        {
            sbd_fm = 1.0;
            sbd_transient_env = 0.3 + 0.7 * accent;
            sbd_body_env = sbd_transient_env;
            sbd_body_env_pulse_width = cast(sample_rate() * 0.001, i32);
            sbd_fm_pulse_width = cast(sample_rate() * 0.0013, i32);
        }

        f32 sg = sbd_sustain_gain;
        f32 sg_inc = (accent * decay - sg) / fsize;

        for (i32 i = 0; (i < size); ++i)
        {
            sbd_phase_noise = sbd_phase_noise + 0.002 * (rng_float() - 0.5 - sbd_phase_noise);
            f32 mix = 0.0;
            if (sustain)
            {
                f0m = f0m + f0_inc;
                sbd_phase = sbd_phase + f0m;
                if (sbd_phase >= 1.0) sbd_phase = sbd_phase - 1.0;
                f32 body = sbd_distorted_sine(sbd_phase, sbd_phase_noise, dirtiness);
                sg = sg + sg_inc;
                mix = mix - sbd_transistor_vca(body, sg);
            }
            else
            {
                if (sbd_fm_pulse_width != 0)
                {
                    sbd_fm_pulse_width = sbd_fm_pulse_width - 1;
                    sbd_phase = 0.25;
                }
                else
                {
                    sbd_fm = sbd_fm * fm_decay;
                    f32 fm = 1.0 + fm_envelope_amount * 3.5 * sbd_fm_lp;
                    f0m = f0m + f0_inc;
                    sbd_phase = sbd_phase + fmin(f0m * fm, 0.5);
                    if (sbd_phase >= 1.0) sbd_phase = sbd_phase - 1.0;
                }
                if (sbd_body_env_pulse_width != 0)
                {
                    sbd_body_env_pulse_width = sbd_body_env_pulse_width - 1;
                }
                else
                {
                    sbd_body_env = sbd_body_env * body_env_decay;
                    sbd_transient_env = sbd_transient_env * transient_env_decay;
                }
                f32 envelope_lp_f = 0.1;
                sbd_body_env_lp = sbd_body_env_lp + envelope_lp_f * (sbd_body_env - sbd_body_env_lp);
                sbd_transient_env_lp = sbd_transient_env_lp + envelope_lp_f * (sbd_transient_env - sbd_transient_env_lp);
                sbd_fm_lp = sbd_fm_lp + envelope_lp_f * (sbd_fm - sbd_fm_lp);

                f32 body = sbd_distorted_sine(sbd_phase, sbd_phase_noise, dirtiness);
                // click_.Process(in)
                f32 click_in = sbd_body_env_pulse_width != 0 ? 0.0 : 1.0;
                f32 error = click_in - sbd_click_lp;
                sbd_click_lp = sbd_click_lp + (error > 0.0 ? 0.5 : 0.1) * error;
                sbd_click_hp = sbd_click_hp + 0.04 * (sbd_click_lp - sbd_click_hp);
                svf_tick(1, sbd_click_lp - sbd_click_hp);
                f32 click = svf_lp;
                // noise_.Render()
                f32 sample = rng_float();
                sbd_noise_lp = sbd_noise_lp + 0.05 * (sample - sbd_noise_lp);
                sbd_noise_hp = sbd_noise_hp + 0.005 * (sbd_noise_lp - sbd_noise_hp);
                f32 transient = click + (sbd_noise_lp - sbd_noise_hp);

                mix = mix - sbd_transistor_vca(body, sbd_body_env_lp);
                mix = mix - transient * sbd_transient_env_lp * transient_level;
            }
            sbd_tone_lp = sbd_tone_lp + tone_f * (mix - sbd_tone_lp);
            abuf[i] = sbd_tone_lp;
        }
        sbd_f0 = f0m;
        sbd_sustain_gain = sg;
    }
