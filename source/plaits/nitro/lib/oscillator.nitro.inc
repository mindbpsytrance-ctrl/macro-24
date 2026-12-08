// plaits/dsp/oscillator/oscillator.h (Emilie Gillet, MIT): the band-limited Oscillator,
// up to 8 instances (state arrays indexed by instance). osc_render writes osc[0 .. size).
// Shapes (OscillatorShape): 0 impulse train, 1 saw, 2 triangle, 3 slope, 4 square,
// 5 square bright, 6 square dark, 7 square triangle.

    f32[8] os_phase;
    f32[8] os_next_sample;
    f32[8] os_lp_state;
    f32[8] os_hp_state;
    i32[8] os_high;
    f32[8] os_frequency;
    f32[8] os_pw;

    void osc_init(i32 k)
    {
        os_phase[k] = 0.5;
        os_next_sample[k] = 0.0;
        os_lp_state[k] = 1.0;
        os_hp_state[k] = 0.0;
        os_high[k] = 1;
        os_frequency[k] = 0.001;
        os_pw[k] = 0.5;
    }

    // Render<shape, false, false>: no external FM.
    void osc_render(i32 k, i32 shape, f32 frequency_in, f32 pw_in, i32 size)
    {
        f32 frequency_target = constrain(frequency_in, kMinFrequency, kMaxFrequency);
        f32 pw_target = constrain(pw_in, fabs(frequency_target) * 2.0, 1.0 - 2.0 * fabs(frequency_target));

        f32 fsize = cast(size, f32);
        f32 fm = os_frequency[k];
        f32 fm_inc = (frequency_target - fm) / fsize;
        f32 pwm = os_pw[k];
        f32 pwm_inc = (pw_target - pwm) / fsize;

        f32 phase = os_phase[k];
        f32 lp_state = os_lp_state[k];
        f32 hp_state = os_hp_state[k];
        bool high = os_high[k] != 0;
        f32 next_sample = os_next_sample[k];

        for (i32 i = 0; (i < size); ++i)
        {
            f32 this_sample = next_sample;
            next_sample = 0.0;

            fm = fm + fm_inc;
            f32 frequency = fm;
            f32 pw = 0.5;
            if ((shape != 7) && (shape != 2))
            {
                pwm = pwm + pwm_inc;   // pwm.Next() is not called for these two shapes
                pw = pwm;
            }
            phase = phase + frequency;

            if (shape <= 1)
            {
                if (phase >= 1.0)
                {
                    phase = phase - 1.0;
                    f32 t = phase / frequency;
                    this_sample = this_sample - this_blep(t);
                    next_sample = next_sample - next_blep(t);
                }
                next_sample = next_sample + phase;
                if (shape == 1)
                {
                    osc[i] = 2.0 * this_sample - 1.0;
                }
                else
                {
                    lp_state = lp_state + 0.25 * ((hp_state - this_sample) - lp_state);
                    osc[i] = 4.0 * lp_state;
                    hp_state = this_sample;
                }
            }
            else if (shape <= 3)
            {
                f32 slope_up = 2.0;
                f32 slope_down = 2.0;
                if (shape == 3)
                {
                    slope_up = 1.0 / pw;
                    slope_down = 1.0 / (1.0 - pw);
                }
                if (high != (phase < pw))
                {
                    f32 t = (phase - pw) / frequency;
                    f32 discontinuity = (slope_up + slope_down) * frequency;
                    this_sample = this_sample - this_integrated_blep(t) * discontinuity;
                    next_sample = next_sample - next_integrated_blep(t) * discontinuity;
                    high = phase < pw;
                }
                if (phase >= 1.0)
                {
                    phase = phase - 1.0;
                    f32 t = phase / frequency;
                    f32 discontinuity = (slope_up + slope_down) * frequency;
                    this_sample = this_sample + this_integrated_blep(t) * discontinuity;
                    next_sample = next_sample + next_integrated_blep(t) * discontinuity;
                    high = true;
                }
                next_sample = next_sample + (high ? phase * slope_up : 1.0 - (phase - pw) * slope_down);
                osc[i] = 2.0 * this_sample - 1.0;
            }
            else
            {
                if (high != (phase >= pw))
                {
                    f32 t = (phase - pw) / frequency;
                    this_sample = this_sample + this_blep(t);
                    next_sample = next_sample + next_blep(t);
                    high = phase >= pw;
                }
                if (phase >= 1.0)
                {
                    phase = phase - 1.0;
                    f32 t = phase / frequency;
                    this_sample = this_sample - this_blep(t);
                    next_sample = next_sample - next_blep(t);
                    high = false;
                }
                next_sample = next_sample + (phase < pw ? 0.0 : 1.0);

                if (shape == 7)
                {
                    f32 integrator_coefficient = frequency * 0.0625;
                    this_sample = 128.0 * (this_sample - 0.5);
                    lp_state = lp_state + integrator_coefficient * (this_sample - lp_state);
                    osc[i] = lp_state;
                }
                else if (shape == 6)
                {
                    f32 integrator_coefficient = frequency * 2.0;
                    this_sample = 4.0 * (this_sample - 0.5);
                    lp_state = lp_state + integrator_coefficient * (this_sample - lp_state);
                    osc[i] = lp_state;
                }
                else if (shape == 5)
                {
                    f32 integrator_coefficient = frequency * 2.0;
                    this_sample = 2.0 * this_sample - 1.0;
                    lp_state = lp_state + integrator_coefficient * (this_sample - lp_state);
                    osc[i] = (this_sample - lp_state) * 0.5;
                }
                else
                {
                    this_sample = 2.0 * this_sample - 1.0;
                    osc[i] = this_sample;
                }
            }
        }

        os_frequency[k] = fm;
        os_pw[k] = pwm;
        os_phase[k] = phase;
        os_lp_state[k] = lp_state;
        os_hp_state[k] = hp_state;
        os_high[k] = high ? 1 : 0;
        os_next_sample[k] = next_sample;
    }
