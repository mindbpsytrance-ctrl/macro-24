// plaits/dsp/oscillator/variable_shape_oscillator.h (Emilie Gillet, MIT): up to 4 instances.
// vs_render_full = Render<enable_sync, output_phase>(master, f, pw, waveshape, pm, ...),
// vs_render = Render<enable_sync, false>. Both write osc[0 .. size).

    f32[4] vs_master_phase;
    f32[4] vs_slave_phase;
    f32[4] vs_next_sample;
    f32[4] vs_previous_pw;
    i32[4] vs_high;
    f32[4] vs_master_frequency;
    f32[4] vs_slave_frequency;
    f32[4] vs_pw;
    f32[4] vs_waveshape;

    f32[4] vs_phase_modulation;

    void vs_init(i32 k)
    {
        vs_master_phase[k] = 0.0;
        vs_slave_phase[k] = 0.0;
        vs_next_sample[k] = 0.0;
        vs_previous_pw[k] = 0.5;
        vs_high[k] = 0;
        vs_master_frequency[k] = 0.0;
        vs_slave_frequency[k] = 0.01;
        vs_pw[k] = 0.5;
        vs_waveshape[k] = 0.0;
        vs_phase_modulation[k] = 0.0;
    }


    f32 vs_naive(f32 phase, f32 pw, f32 slope_up, f32 slope_down, f32 triangle_amount, f32 square_amount)
    {
        f32 saw = phase;
        f32 square = phase < pw ? 0.0 : 1.0;
        f32 triangle = phase < pw ? phase * slope_up : 1.0 - (phase - pw) * slope_down;
        saw = saw + (square - saw) * square_amount;
        saw = saw + (triangle - saw) * triangle_amount;
        return saw;
    }

    void vs_render_full(i32 k, bool enable_sync, bool output_phase, f32 master_frequency_in, f32 frequency_in, f32 pw_in,
                        f32 waveshape_in, f32 phase_modulation_amount, i32 size)
    {
        f32 master_frequency_target = master_frequency_in;
        f32 frequency_target = frequency_in;
        f32 pw_target = pw_in;
        if (master_frequency_target >= kMaxFrequency) master_frequency_target = kMaxFrequency;
        if (frequency_target >= kMaxFrequency) frequency_target = kMaxFrequency;
        if (frequency_target >= 0.25)
        {
            pw_target = 0.5;
        }
        else
        {
            pw_target = constrain(pw_target, frequency_target * 2.0, 1.0 - 2.0 * frequency_target);
        }

        f32 fsize = cast(size, f32);
        f32 master_fm = vs_master_frequency[k];
        f32 master_fm_inc = (master_frequency_target - master_fm) / fsize;
        f32 fm = vs_slave_frequency[k];
        f32 fm_inc = (frequency_target - fm) / fsize;
        f32 pwm = vs_pw[k];
        f32 pwm_inc = (pw_target - pwm) / fsize;
        f32 wsm = vs_waveshape[k];
        f32 wsm_inc = (waveshape_in - wsm) / fsize;
        f32 pmm = vs_phase_modulation[k];
        f32 pmm_inc = (phase_modulation_amount - pmm) / fsize;

        f32 master_phase = vs_master_phase[k];
        f32 slave_phase = vs_slave_phase[k];
        f32 previous_pw = vs_previous_pw[k];
        bool high = vs_high[k] != 0;
        f32 next_sample = vs_next_sample[k];

        for (i32 i = 0; (i < size); ++i)
        {
            bool reset = false;
            bool transition_during_reset = false;
            f32 reset_time = 0.0;

            f32 this_sample = next_sample;
            next_sample = 0.0;

            master_fm = master_fm + master_fm_inc;
            fm = fm + fm_inc;
            pwm = pwm + pwm_inc;
            wsm = wsm + wsm_inc;
            f32 master_frequency = master_fm;
            f32 slave_frequency = fm;
            f32 pw = pwm;
            f32 waveshape = wsm;

            f32 square_amount = fmax(waveshape - 0.5, 0.0) * 2.0;
            f32 triangle_amount = fmax(1.0 - waveshape * 2.0, 0.0);
            f32 slope_up = 1.0 / pw;
            f32 slope_down = 1.0 / (1.0 - pw);

            if (enable_sync)
            {
                master_phase = master_phase + master_frequency;
                if (master_phase >= 1.0)
                {
                    master_phase = master_phase - 1.0;
                    reset_time = master_phase / master_frequency;
                    f32 slave_phase_at_reset = slave_phase + (1.0 - reset_time) * slave_frequency;
                    reset = true;
                    if (slave_phase_at_reset >= 1.0)
                    {
                        slave_phase_at_reset = slave_phase_at_reset - 1.0;
                        transition_during_reset = true;
                    }
                    if (!high && (slave_phase_at_reset >= pw))
                    {
                        transition_during_reset = true;
                    }
                    f32 value = vs_naive(slave_phase_at_reset, pw, slope_up, slope_down, triangle_amount, square_amount);
                    this_sample = this_sample - value * this_blep(reset_time);
                    next_sample = next_sample - value * next_blep(reset_time);
                }
            }
            else if (output_phase)
            {
                master_phase = master_phase + master_frequency;
                if (master_phase >= 1.0) master_phase = master_phase - 1.0;
            }

            slave_phase = slave_phase + slave_frequency;
            while (transition_during_reset || !reset)
            {
                if (!high)
                {
                    if (slave_phase < pw) break;
                    f32 t = (slave_phase - pw) / (previous_pw - pw + slave_frequency);
                    f32 triangle_step = (slope_up + slope_down) * slave_frequency;
                    triangle_step = triangle_step * triangle_amount;
                    this_sample = this_sample + square_amount * this_blep(t);
                    next_sample = next_sample + square_amount * next_blep(t);
                    this_sample = this_sample - triangle_step * this_integrated_blep(t);
                    next_sample = next_sample - triangle_step * next_integrated_blep(t);
                    high = true;
                }
                if (high)
                {
                    if (slave_phase < 1.0) break;
                    slave_phase = slave_phase - 1.0;
                    f32 t = slave_phase / slave_frequency;
                    f32 triangle_step = (slope_up + slope_down) * slave_frequency;
                    triangle_step = triangle_step * triangle_amount;
                    this_sample = this_sample - (1.0 - triangle_amount) * this_blep(t);
                    next_sample = next_sample - (1.0 - triangle_amount) * next_blep(t);
                    this_sample = this_sample + triangle_step * this_integrated_blep(t);
                    next_sample = next_sample + triangle_step * next_integrated_blep(t);
                    high = false;
                }
            }

            if (enable_sync && reset)
            {
                slave_phase = reset_time * slave_frequency;
                high = false;
            }

            next_sample = next_sample + vs_naive(slave_phase, pw, slope_up, slope_down, triangle_amount, square_amount);
            previous_pw = pw;
            if (output_phase)
            {
                f32 phasor = master_phase;
                if (enable_sync)
                {
                    f32 w = 4.0 * (1.0 - master_phase) * master_phase;
                    this_sample = this_sample * (w * (2.0 - w));
                    f32 p2 = phasor * phasor;
                    phasor = phasor + (p2 * p2 - phasor) * fabs(pw - 0.5) * 2.0;
                }
                pmm = pmm + pmm_inc;
                osc[i] = phasor + pmm * this_sample;
            }
            else
            {
                osc[i] = 2.0 * this_sample - 1.0;
            }
        }

        vs_master_frequency[k] = master_fm;
        vs_slave_frequency[k] = fm;
        vs_pw[k] = pwm;
        vs_waveshape[k] = wsm;
        vs_phase_modulation[k] = pmm;
        vs_master_phase[k] = master_phase;
        vs_slave_phase[k] = slave_phase;
        vs_previous_pw[k] = previous_pw;
        vs_high[k] = high ? 1 : 0;
        vs_next_sample[k] = next_sample;
    }


    void vs_render(i32 k, bool enable_sync, f32 master_frequency_in, f32 frequency_in, f32 pw_in, f32 waveshape_in, i32 size)
    {
        vs_render_full(k, enable_sync, false, master_frequency_in, frequency_in, pw_in, waveshape_in, 0.0, size);
    }
