// Plaits "virtual analog" engine (VA_VARIANT 2): state and functions, included by a component.
// Port of plaits/dsp/engine/virtual_analog_engine.cc and the oscillators it uses
// (VariableShapeOscillator, VariableSawOscillator), by Emilie Gillet, MIT license.
//
// The C++ renders blocks of block_size samples with parameters read at the block's start:
// render_block(note, harmonics, timbre, morph, size) fills obuf (OUT) and abuf (AUX).
// Engine interface: va_init() (Init), va_reset() (Reset), va_render(...) (Render).

    const f32 kVariableSawNotchDepth = 0.2;


    // VariableShapeOscillator instances (lib): 0 = primary_, 1 = auxiliary_, 2 = sync_.
@INCLUDE ../lib/variable_shape_oscillator.nitro.inc@

    // VariableSawOscillator variable_saw_.
    f32 saw_phase = 0.0;
    f32 saw_next_sample = 0.0;
    f32 saw_previous_pw = 0.5;
    i32 saw_high = 0;
    f32 saw_frequency = 0.01;
    f32 saw_pw = 0.5;
    f32 saw_waveshape = 0.0;

    // The engine's own interpolated gains.
    f32 auxiliary_amount = 0.0;
    f32 xmod_amount = 0.0;


    // ---- VariableSawOscillator::Render into osc[0 .. size) ----

    void saw_render(f32 frequency_in, f32 pw_in, f32 waveshape_in, i32 size)
    {
        f32 frequency_target = frequency_in;
        f32 pw_target = pw_in;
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
        f32 fm = saw_frequency;
        f32 fm_inc = (frequency_target - fm) / fsize;
        f32 pwm = saw_pw;
        f32 pwm_inc = (pw_target - pwm) / fsize;
        f32 wsm = saw_waveshape;
        f32 wsm_inc = (waveshape_in - wsm) / fsize;

        f32 phase = saw_phase;
        f32 previous_pw = saw_previous_pw;
        bool high = saw_high != 0;
        f32 next_sample = saw_next_sample;

        for (i32 i = 0; (i < size); ++i)
        {
            f32 this_sample = next_sample;
            next_sample = 0.0;

            fm = fm + fm_inc;
            pwm = pwm + pwm_inc;
            wsm = wsm + wsm_inc;
            f32 frequency = fm;
            f32 pw = pwm;
            f32 triangle_amount = wsm;
            f32 notch_amount = 1.0 - wsm;
            f32 slope_up = 1.0 / pw;
            f32 slope_down = 1.0 / (1.0 - pw);

            phase = phase + frequency;
            if (!high && (phase >= pw))
            {
                f32 triangle_step = (slope_up + slope_down) * frequency * triangle_amount;
                f32 notch = (kVariableSawNotchDepth + 1.0 - pw) * notch_amount;
                f32 t = (phase - pw) / (previous_pw - pw + frequency);
                this_sample = this_sample + notch * this_blep(t);
                next_sample = next_sample + notch * next_blep(t);
                this_sample = this_sample - triangle_step * this_integrated_blep(t);
                next_sample = next_sample - triangle_step * next_integrated_blep(t);
                high = true;
            }
            else if (phase >= 1.0)
            {
                phase = phase - 1.0;
                f32 triangle_step = (slope_up + slope_down) * frequency * triangle_amount;
                f32 notch = (kVariableSawNotchDepth + 1.0) * notch_amount;
                f32 t = phase / frequency;
                this_sample = this_sample - notch * this_blep(t);
                next_sample = next_sample - notch * next_blep(t);
                this_sample = this_sample + triangle_step * this_integrated_blep(t);
                next_sample = next_sample + triangle_step * next_integrated_blep(t);
                high = false;
            }

            f32 notch_saw = phase < pw ? phase : 1.0 + kVariableSawNotchDepth;
            f32 triangle = phase < pw ? phase * slope_up : 1.0 - (phase - pw) * slope_down;
            next_sample = next_sample + (notch_saw * notch_amount + triangle * triangle_amount);   // += ComputeNaiveSample(...)
            previous_pw = pw;

            osc[i] = (2.0 * this_sample - 1.0) / (1.0 + kVariableSawNotchDepth);
        }

        saw_frequency = fm;
        saw_pw = pwm;
        saw_waveshape = wsm;
        saw_phase = phase;
        saw_previous_pw = previous_pw;
        saw_high = high ? 1 : 0;
        saw_next_sample = next_sample;
    }

    // ---- VirtualAnalogEngine ----

    f32 squash(f32 x) { return x * x * (3.0 - 2.0 * x); }

    f32 interval(i32 i)
    {
        if (i == 0) return 0.0;
        if (i == 1) return 7.01;
        if (i == 2) return 12.01;
        if (i == 3) return 19.01;
        return 24.01;
    }

    f32 compute_detuning(f32 detune_in)
    {
        f32 detune = constrain(2.05 * detune_in - 1.025, -1.0, 1.0);
        f32 sign = detune < 0.0 ? -1.0 : 1.0;
        detune = detune * sign * 3.9999;
        i32 detune_integral = cast(detune, i32);
        f32 detune_fractional = detune - cast(detune_integral, f32);
        f32 a = interval(detune_integral);
        f32 b = interval(detune_integral + 1);
        return (a + (b - a) * squash(squash(detune_fractional))) * sign;
    }

    void va_reset() { }

    void va_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 sync_amount = p_timbre * p_timbre;
        f32 auxiliary_detune = compute_detuning(p_harmonics);
        f32 primary_f = note_to_frequency(p_note);
        f32 auxiliary_f = note_to_frequency(p_note + auxiliary_detune);
        f32 primary_sync_f = note_to_frequency(p_note + sync_amount * 48.0);
        f32 auxiliary_sync_f = note_to_frequency(p_note + auxiliary_detune + sync_amount * 48.0);

        f32 shape = constrain(p_morph * 1.5, 0.0, 1.0);
        f32 pw = constrain(0.5 + (p_morph - 0.66) * 1.46, 0.5, 0.995);

        // Monster sync to AUX.
        vs_render(0, true, primary_f, primary_sync_f, pw, shape, size);
        for (i32 i = 0; (i < size); ++i) obuf[i] = osc[i];
        vs_render(1, true, auxiliary_f, auxiliary_sync_f, pw, shape, size);
        for (i32 i = 0; (i < size); ++i) abuf[i] = (osc[i] - obuf[i]) * 0.5;

        // Double varishape to OUT.
        f32 square_pw = constrain(1.3 * p_timbre - 0.15, 0.005, 0.5);
        f32 square_sync_ratio = p_timbre < 0.5 ? 0.0 : (p_timbre - 0.5) * (p_timbre - 0.5) * 4.0 * 48.0;
        f32 square_gain = fmin(p_timbre * 8.0, 1.0);

        f32 saw_pw_value = p_morph < 0.5 ? p_morph + 0.5 : 1.0 - (p_morph - 0.5) * 2.0;
        saw_pw_value = constrain(saw_pw_value * 1.1, 0.005, 1.0);
        f32 saw_shape = constrain(10.0 - 21.0 * p_morph, 0.0, 1.0);
        f32 saw_gain = constrain(8.0 * (1.0 - p_morph), 0.02, 1.0);

        f32 square_sync_f = note_to_frequency(p_note + square_sync_ratio);

        vs_render(2, true, primary_f, square_sync_f, square_pw, 1.0, size);
        for (i32 i = 0; (i < size); ++i) temp[i] = osc[i];
        saw_render(auxiliary_f, saw_pw_value, saw_shape, size);

        f32 norm = 1.0 / fmax(square_gain, saw_gain);
        f32 fsize = cast(size, f32);
        f32 sq = auxiliary_amount;
        f32 sq_inc = (square_gain * 0.3 * norm - sq) / fsize;
        f32 sw = xmod_amount;
        f32 sw_inc = (saw_gain * 0.5 * norm - sw) / fsize;
        for (i32 i = 0; (i < size); ++i)
        {
            sw = sw + sw_inc;
            sq = sq + sq_inc;
            obuf[i] = osc[i] * sw + sq * temp[i];
        }
        auxiliary_amount = sq;
        xmod_amount = sw;
    }

    void va_init()
    {
        for (i32 k = 0; (k < 3); ++k) vs_init(k);
        vs_master_phase[1] = 0.25;   // auxiliary_.set_master_phase(0.25f)
        saw_phase = 0.0;
        saw_next_sample = 0.0;
        saw_previous_pw = 0.5;
        saw_high = 0;
        saw_frequency = 0.01;
        saw_pw = 0.5;
        saw_waveshape = 0.0;
        auxiliary_amount = 0.0;
        xmod_amount = 0.0;
        for (i32 i = 0; (i < 24); ++i)
        {
            obuf[i] = 0.0;
            abuf[i] = 0.0;
            temp[i] = 0.0;
            osc[i] = 0.0;
        }
        pos = 0;
    }

