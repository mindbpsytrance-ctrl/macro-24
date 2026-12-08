// plaits/dsp/engine/swarm_engine.cc / .h (Emilie Gillet, MIT): 8 voices, each a grain
// envelope driving a band-limited saw (OUT) and a sine (AUX).

@INCLUDE ../lib/fast_sine_oscillator.nitro.inc@

    f32[8] sw_rank;
    // GrainEnvelope
    f32[8] sw_from;
    f32[8] sw_interval;
    f32[8] sw_phase;
    f32[8] sw_fm;
    f32[8] sw_amplitude;
    f32[8] sw_previous_size_ratio;
    f32[8] sw_filter_coefficient;
    // AdditiveSawOscillator
    f32[8] as_phase;
    f32[8] as_next_sample;
    f32[8] as_frequency;
    f32[8] as_gain;

    void swarm_init() { }

    void swarm_reset()
    {
        f32 n = 3.0;   // (kNumSwarmVoices - 1) / 2, integer division
        for (i32 i = 0; (i < 8); ++i)
        {
            sw_rank[i] = (cast(i, f32) - n) / n;
            sw_from[i] = 0.0;
            sw_interval[i] = 1.0;
            sw_phase[i] = 1.0;
            sw_fm[i] = 0.0;
            sw_amplitude[i] = 0.5;
            sw_previous_size_ratio[i] = 0.0;
            sw_filter_coefficient[i] = 0.0;
            as_phase[i] = 0.0;
            as_next_sample[i] = 0.0;
            as_frequency[i] = 0.01;
            as_gain[i] = 0.0;
            fs_init(i);
        }
    }

    void sw_step(i32 k, f32 rate, bool burst_mode, bool start_burst)
    {
        bool randomize = false;
        if (start_burst)
        {
            sw_phase[k] = 0.5;
            sw_fm[k] = 16.0;
            randomize = true;
        }
        else
        {
            sw_phase[k] = sw_phase[k] + rate * sw_fm[k];
            if (sw_phase[k] >= 1.0)
            {
                sw_phase[k] = sw_phase[k] - cast(cast(sw_phase[k], i32), f32);
                randomize = true;
            }
        }
        if (randomize)
        {
            sw_from[k] = sw_from[k] + sw_interval[k];
            sw_interval[k] = rng_float() - sw_from[k];
            if (burst_mode)
            {
                sw_fm[k] = sw_fm[k] * (0.8 + 0.2 * rng_float());
            }
            else
            {
                sw_fm[k] = 0.5 + 1.5 * rng_float();
            }
        }
    }

    f32 sw_frequency(i32 k, f32 size_ratio)
    {
        if (size_ratio < 1.0) return 2.0 * (sw_from[k] + sw_interval[k] * sw_phase[k]) - 1.0;
        return sw_from[k];
    }

    f32 sw_envelope_amplitude(i32 k, f32 size_ratio)
    {
        f32 target_amplitude = 1.0;
        if (size_ratio >= 1.0)
        {
            f32 phase = constrain((sw_phase[k] - 0.5) * size_ratio, -1.0, 1.0);
            f32 e = sine(0.5 * phase + 1.25);
            target_amplitude = 0.5 * (e + 1.0);
        }
        if ((size_ratio >= 1.0) != (sw_previous_size_ratio[k] >= 1.0))
        {
            sw_filter_coefficient[k] = 0.5;
        }
        sw_filter_coefficient[k] = sw_filter_coefficient[k] * 0.95;
        sw_previous_size_ratio[k] = size_ratio;
        sw_amplitude[k] = sw_amplitude[k] + (0.5 - sw_filter_coefficient[k]) * (target_amplitude - sw_amplitude[k]);
        return sw_amplitude[k];
    }

    void as_render(i32 k, f32 frequency_in, f32 level, i32 size)
    {
        f32 frequency = frequency_in;
        if (frequency >= kMaxFrequency) frequency = kMaxFrequency;
        f32 fsize = cast(size, f32);
        f32 fm = as_frequency[k];
        f32 fm_inc = (frequency - fm) / fsize;
        f32 gain = as_gain[k];
        f32 gain_inc = (level - gain) / fsize;
        f32 next_sample = as_next_sample[k];
        f32 phase = as_phase[k];
        for (i32 i = 0; (i < size); ++i)
        {
            f32 this_sample = next_sample;
            next_sample = 0.0;
            fm = fm + fm_inc;
            f32 f = fm;
            phase = phase + f;
            if (phase >= 1.0)
            {
                phase = phase - 1.0;
                f32 t = phase / f;
                this_sample = this_sample - this_blep(t);
                next_sample = next_sample - next_blep(t);
            }
            next_sample = next_sample + phase;
            gain = gain + gain_inc;
            obuf[i] = obuf[i] + (2.0 * this_sample - 1.0) * gain;
        }
        as_phase[k] = phase;
        as_next_sample[k] = next_sample;
        as_frequency[k] = fm;
        as_gain[k] = gain;
    }

    void swarm_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 control_rate = cast(size, f32);
        f32 density = note_to_frequency(p_timbre * 120.0) * 0.025 * control_rate;
        f32 spread = p_harmonics * p_harmonics * p_harmonics;
        f32 size_ratio = 0.25 * semitones_to_ratio((1.0 - p_morph) * 84.0);
        bool burst_mode = (p_trigger & 2) == 0;
        bool start_burst = (p_trigger & 1) != 0;

        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.0;
            abuf[i] = 0.0;
        }
        for (i32 k = 0; (k < 8); ++k)
        {
            sw_step(k, density, burst_mode, start_burst);
            f32 amplitude = sw_envelope_amplitude(k, size_ratio) * (1.0 / 8.0);
            f32 expo_amount = sw_frequency(k, size_ratio);
            f32 rank = sw_rank[k];
            f32 f = f0 * semitones_to_ratio(48.0 * expo_amount * spread * rank);
            f32 linear_amount = rank * (rank + 0.01) * spread * 0.25;
            f = f * (1.0 + linear_amount);
            as_render(k, f, amplitude, size);
            fs_render_add(k, f, amplitude, true, size);
            size_ratio = size_ratio * 0.97;
        }
    }
