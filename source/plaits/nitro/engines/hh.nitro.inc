// plaits/dsp/engine/hi_hat_engine.cc, drums/hi_hat.h (Emilie Gillet, MIT):
// HiHat<SquareNoise, SwingVCA, resonance, one-stage envelope> on OUT,
// HiHat<RingModNoise, LinearVCA, no resonance, two-stage envelope> on AUX.
// Hi-hat k uses SVF 2k (noise coloration) and 2k + 1 (high-pass); the ring-mod noise uses
// Oscillators 0..5. Both render into temp, then copy to obuf / abuf.

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/oscillator.nitro.inc@

    u32[6] sqn_phase;
    f32[6] sqn_ratios;
    u32[6] sqn_increment;
    u32[6] sqn_ph;
    f32[24] hh_t1;
    f32[2] hh_envelope;
    f32[2] hh_noise_clock;
    f32[2] hh_noise_sample;
    f32[2] hh_sustain_gain;

    void hh_init()
    {
        for (i32 i = 0; (i < 6); ++i)
        {
            sqn_phase[i] = cast(0, u32);
            osc_init(i);
        }
        sqn_ratios = [1.0, 1.304, 1.466, 1.787, 1.932, 2.536];
        for (i32 k = 0; (k < 2); ++k)
        {
            hh_envelope[k] = 0.0;
            hh_noise_clock[k] = 0.0;
            hh_noise_sample[k] = 0.0;
            hh_sustain_gain[k] = 0.0;
            svf_init(2 * k);
            svf_init(2 * k + 1);
        }
    }

    void hh_reset() { }

    void square_noise_render(f32 f0, i32 size)
    {
        for (i32 i = 0; (i < 6); ++i)
        {
            f32 f = f0 * sqn_ratios[i];
            if (f >= 0.499) f = 0.499;
            sqn_increment[i] = cast(f * 4294967296.0, u32);
            sqn_ph[i] = sqn_phase[i];
        }
        u32 one = cast(1, u32);
        for (i32 n = 0; (n < size); ++n)
        {
            u32 noise = cast(0, u32);
            for (i32 i = 0; (i < 6); ++i)
            {
                sqn_ph[i] = sqn_ph[i] + sqn_increment[i];
                noise = noise + ((sqn_ph[i] >> 31) & one);
            }
            temp[n] = 0.33 * cast(noise, f32) - 1.0;
        }
        for (i32 i = 0; (i < 6); ++i) sqn_phase[i] = sqn_ph[i];
    }

    void ring_mod_pair(i32 k, f32 fa, f32 fb, i32 size)
    {
        osc_render(k, 4, fa, 0.5, size);
        for (i32 n = 0; (n < size); ++n) hh_t1[n] = osc[n];
        osc_render(k + 1, 1, fb, 0.5, size);
        for (i32 n = 0; (n < size); ++n) temp[n] = temp[n] + hh_t1[n] * osc[n];
    }

    void ring_mod_noise_render(f32 f0, i32 size)
    {
        f32 ratio = f0 / (0.01 + f0);
        f32 sr = sample_rate();
        f32 f1a = 200.0 / sr * ratio;
        f32 f1b = 7530.0 / sr * ratio;
        f32 f2a = 510.0 / sr * ratio;
        f32 f2b = 8075.0 / sr * ratio;
        f32 f3a = 730.0 / sr * ratio;
        f32 f3b = 10500.0 / sr * ratio;
        for (i32 n = 0; (n < size); ++n) temp[n] = 0.0;
        ring_mod_pair(0, f1a, f1b, size);
        ring_mod_pair(2, f2a, f2b, size);
        ring_mod_pair(4, f3a, f3b, size);
    }

    void hh_render_one(i32 k, bool sustain, bool trigger, f32 accent, f32 f0, f32 tone, f32 decay, f32 noisiness_in, i32 size)
    {
        bool resonance = k == 0;
        bool two_stage_envelope = k == 1;
        f32 envelope_decay = 1.0 - 0.003 * semitones_to_ratio(-decay * 84.0);
        f32 cut_decay = 1.0 - 0.0025 * semitones_to_ratio(-decay * 36.0);
        if (trigger)
        {
            hh_envelope[k] = (1.5 + 0.5 * (1.0 - decay)) * (0.3 + 0.7 * accent);
        }

        if (k == 0) square_noise_render(2.0 * f0, size);
        else ring_mod_noise_render(2.0 * f0, size);

        f32 cutoff = 150.0 / sample_rate() * semitones_to_ratio(tone * 72.0);
        cutoff = constrain(cutoff, 0.0, 16000.0 / sample_rate());
        svf_set_g_q(2 * k, tan_accurate(cutoff), resonance ? 3.0 + 3.0 * tone : 1.0);
        for (i32 n = 0; (n < size); ++n)
        {
            svf_tick(2 * k, temp[n]);
            temp[n] = svf_bp;
        }

        f32 noisiness = noisiness_in * noisiness_in;
        f32 noise_f = constrain(f0 * (16.0 + 16.0 * (1.0 - noisiness)), 0.0, 0.5);
        for (i32 n = 0; (n < size); ++n)
        {
            hh_noise_clock[k] = hh_noise_clock[k] + noise_f;
            if (hh_noise_clock[k] >= 1.0)
            {
                hh_noise_clock[k] = hh_noise_clock[k] - 1.0;
                hh_noise_sample[k] = rng_float() - 0.5;
            }
            temp[n] = temp[n] + noisiness * (hh_noise_sample[k] - temp[n]);
        }

        f32 sg = hh_sustain_gain[k];
        f32 sg_inc = (accent * decay - sg) / cast(size, f32);
        for (i32 n = 0; (n < size); ++n)
        {
            hh_envelope[k] = hh_envelope[k] * ((hh_envelope[k] > 0.5 || !two_stage_envelope) ? envelope_decay : cut_decay);
            f32 gain = hh_envelope[k];
            if (sustain)
            {
                sg = sg + sg_inc;
                gain = sg;
            }
            f32 s = temp[n];
            if (k == 0)
            {
                s = s * (s > 0.0 ? 4.0 : 0.1);
                s = s / (1.0 + fabs(s));
                temp[n] = (s + 0.1) * gain;
            }
            else
            {
                temp[n] = s * gain;
            }
        }
        hh_sustain_gain[k] = sg;

        svf_set_g_q(2 * k + 1, tan_accurate(cutoff), 0.5);
        for (i32 n = 0; (n < size); ++n)
        {
            svf_tick(2 * k + 1, temp[n]);
            if (k == 0) obuf[n] = svf_hp;
            else abuf[n] = svf_hp;
        }
    }

    void hh_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        bool sustain = (p_trigger & 2) != 0;
        bool trigger = (p_trigger & 1) != 0;
        hh_render_one(0, sustain, trigger, p_accent, f0, p_timbre, p_morph, p_harmonics, size);
        hh_render_one(1, sustain, trigger, p_accent, f0, p_timbre, p_morph, p_harmonics, size);
    }
