// plaits/dsp/engine2/chiptune_engine.cc, arpeggiator.h, oscillator/super_square_oscillator.h,
// oscillator/nes_triangle_oscillator.h (Emilie Gillet, MIT): square-wave chords (or an
// arpeggio when clocked) on OUT, NES triangle bass on AUX. Hysteresis quantizer 1 picks the
// arpeggio pattern (0 is the chord bank's).

@INCLUDE ../lib/chord_bank.nitro.inc@

    // SuperSquareOscillator x5
    f32[5] sq_master_phase;
    f32[5] sq_slave_phase;
    f32[5] sq_next_sample;
    i32[5] sq_high;
    f32[5] sq_master_frequency;
    f32[5] sq_slave_frequency;
    // NESTriangleOscillator<5>
    f32 nes_phase = 0.0;
    i32 nes_step = 0;
    bool nes_ascending = true;
    f32 nes_next_sample = 0.0;
    f32 nes_frequency = 0.001;
    // Arpeggiator
    i32 arp_mode = 0;
    i32 arp_range = 0;
    i32 arp_note = 0;
    i32 arp_octave = 0;
    i32 arp_direction = 1;

    f32 ct_envelope_shape = 2.0;    // NO_ENVELOPE; the voice sets it
    f32 ct_envelope_state = 0.0;
    f32 ct_aux_envelope_amount = 0.0;
    bool ct_already_enveloped = false;

    void chiptune_init()
    {
        nes_phase = 0.0;
        nes_step = 0;
        nes_ascending = true;
        nes_next_sample = 0.0;
        nes_frequency = 0.001;
        for (i32 k = 0; (k < 5); ++k)
        {
            sq_master_phase[k] = 0.0;
            sq_slave_phase[k] = 0.0;
            sq_next_sample[k] = 0.0;
            sq_high[k] = 0;
            sq_master_frequency[k] = 0.0;
            sq_slave_frequency[k] = 0.01;
        }
        // Upstream's Init only initializes kChordNumNotes (4) voices: the fifth stays in zeroed
        // static memory.
        sq_slave_frequency[4] = 0.0;
        cb_init();
        arp_mode = 0;
        arp_note = 0;
        arp_octave = 0;
        arp_direction = 1;
        hq_init(1, 12, 0.075, false);
        ct_envelope_shape = 2.0;
        ct_envelope_state = 0.0;
        ct_aux_envelope_amount = 0.0;
    }

    void chiptune_reset() { cb_reset(); }

    void arp_clock(i32 num_notes)
    {
        if (num_notes == 1 && arp_range == 1)
        {
            arp_note = 0;
            arp_octave = 0;
        }
        else if (arp_mode == 3)
        {
            while (true)
            {
                u32 w = rng_word();
                i32 octave = cast((w >> 4) & cast(268435455, u32), i32) % arp_range;
                i32 note = cast((w >> 20) & cast(4095, u32), i32) % num_notes;
                if (octave != arp_octave || note != arp_note)
                {
                    arp_octave = octave;
                    arp_note = note;
                    break;
                }
            }
        }
        else
        {
            if (arp_mode == 0) arp_direction = 1;
            if (arp_mode == 1) arp_direction = -1;
            arp_note = arp_note + arp_direction;
            bool done = false;
            while (true)
            {
                if (done) break;
                done = true;
                if (arp_note >= num_notes || arp_note < 0)
                {
                    arp_octave = arp_octave + arp_direction;
                    arp_note = arp_direction > 0 ? 0 : num_notes - 1;
                }
                if (arp_octave >= arp_range || arp_octave < 0)
                {
                    arp_octave = arp_direction > 0 ? 0 : arp_range - 1;
                    if (arp_mode == 2)
                    {
                        arp_direction = -arp_direction;
                        arp_note = arp_direction > 0 ? 1 : num_notes - 2;
                        arp_octave = arp_direction > 0 ? 0 : arp_range - 1;
                        done = false;
                    }
                }
            }
        }
    }

    // SuperSquareOscillator::Render into osc.
    void sq_render(i32 k, f32 frequency_in, f32 shape, i32 size)
    {
        f32 master_frequency_t = frequency_in;
        f32 frequency = frequency_in * (shape < 0.5 ? (0.51 + 0.98 * shape) : 1.0 + 16.0 * (shape - 0.5) * (shape - 0.5));
        if (master_frequency_t >= kMaxFrequency) master_frequency_t = kMaxFrequency;
        if (frequency >= kMaxFrequency) frequency = kMaxFrequency;
        f32 fsize = cast(size, f32);
        f32 mfm = sq_master_frequency[k];
        f32 mfm_inc = (master_frequency_t - mfm) / fsize;
        f32 fm = sq_slave_frequency[k];
        f32 fm_inc = (frequency - fm) / fsize;
        f32 master_phase = sq_master_phase[k];
        f32 slave_phase = sq_slave_phase[k];
        bool high = sq_high[k] != 0;
        f32 next_sample = sq_next_sample[k];
        for (i32 i = 0; (i < size); ++i)
        {
            bool reset = false;
            bool transition_during_reset = false;
            f32 reset_time = 0.0;
            f32 this_sample = next_sample;
            next_sample = 0.0;
            mfm = mfm + mfm_inc;
            fm = fm + fm_inc;
            f32 master_frequency = mfm;
            f32 slave_frequency = fm;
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
                if (!high && slave_phase_at_reset >= 0.5) transition_during_reset = true;
                f32 value = slave_phase_at_reset < 0.5 ? 0.0 : 1.0;
                this_sample = this_sample - value * this_blep(reset_time);
                next_sample = next_sample - value * next_blep(reset_time);
            }
            slave_phase = slave_phase + slave_frequency;
            while (transition_during_reset || !reset)
            {
                if (!high)
                {
                    if (slave_phase < 0.5) break;
                    f32 t = (slave_phase - 0.5) / slave_frequency;
                    this_sample = this_sample + this_blep(t);
                    next_sample = next_sample + next_blep(t);
                    high = true;
                }
                if (high)
                {
                    if (slave_phase < 1.0) break;
                    slave_phase = slave_phase - 1.0;
                    f32 t = slave_phase / slave_frequency;
                    this_sample = this_sample - this_blep(t);
                    next_sample = next_sample - next_blep(t);
                    high = false;
                }
            }
            if (reset)
            {
                slave_phase = reset_time * slave_frequency;
                high = false;
            }
            next_sample = next_sample + (slave_phase < 0.5 ? 0.0 : 1.0);
            osc[i] = 2.0 * this_sample - 1.0;
        }
        sq_master_frequency[k] = mfm;
        sq_slave_frequency[k] = fm;
        sq_master_phase[k] = master_phase;
        sq_slave_phase[k] = slave_phase;
        sq_high[k] = high ? 1 : 0;
        sq_next_sample[k] = next_sample;
    }

    // NESTriangleOscillator<5>::Render into abuf.
    void nes_render(f32 frequency_in, i32 size)
    {
        i32 num_steps = 32;
        i32 half = 16;
        i32 top = 31;
        f32 num_steps_f = 32.0;
        f32 scale = 4.0 / 30.0;
        f32 frequency_t = fmin(frequency_in, 0.25);
        f32 fm = nes_frequency;
        f32 fm_inc = (frequency_t - fm) / cast(size, f32);
        f32 next_sample = nes_next_sample;
        for (i32 i = 0; (i < size); ++i)
        {
            fm = fm + fm_inc;
            f32 frequency = fm;
            nes_phase = nes_phase + frequency;
            f32 fade_to_tri = constrain((frequency - 0.5 / num_steps_f) * 2.0 * num_steps_f, 0.0, 1.0);
            f32 nes_gain = 1.0 - fade_to_tri;
            f32 tri_gain = fade_to_tri * 2.0 / scale;
            f32 this_sample = next_sample;
            next_sample = 0.0;
            if (nes_ascending && nes_phase >= 0.5)
            {
                f32 discontinuity = 4.0 * frequency * tri_gain;
                if (discontinuity != 0.0)
                {
                    f32 t = (nes_phase - 0.5) / frequency;
                    this_sample = this_sample - this_integrated_blep(t) * discontinuity;
                    next_sample = next_sample - next_integrated_blep(t) * discontinuity;
                }
                nes_ascending = false;
            }
            i32 next_step = cast(nes_phase * num_steps_f, i32);
            if (next_step != nes_step)
            {
                bool wrap = false;
                if (next_step >= num_steps)
                {
                    nes_phase = nes_phase - 1.0;
                    next_step = next_step - num_steps;
                    wrap = true;
                }
                f32 discontinuity = next_step < half ? 1.0 : -1.0;
                if (next_step == 0 || next_step == half) discontinuity = 0.0;
                discontinuity = discontinuity * nes_gain;
                if (discontinuity != 0.0)
                {
                    f32 frac = (nes_phase * num_steps_f - cast(next_step, f32));
                    f32 t = frac / (frequency * num_steps_f);
                    this_sample = this_sample + this_blep(t) * discontinuity;
                    next_sample = next_sample + next_blep(t) * discontinuity;
                }
                if (wrap)
                {
                    f32 d2 = 4.0 * frequency * tri_gain;
                    if (d2 != 0.0)
                    {
                        f32 t = nes_phase / frequency;
                        this_sample = this_sample + this_integrated_blep(t) * d2;
                        next_sample = next_sample + next_integrated_blep(t) * d2;
                    }
                    nes_ascending = true;
                }
            }
            nes_step = next_step;
            next_sample = next_sample + nes_gain * cast(nes_step < half ? nes_step : top - nes_step, f32);
            next_sample = next_sample + tri_gain * (nes_phase < 0.5 ? 2.0 * nes_phase : 2.0 - 2.0 * nes_phase);
            abuf[i] = this_sample * scale - 1.0;
        }
        nes_next_sample = next_sample;
        nes_frequency = fm;
    }

    void chiptune_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 shape = p_morph * 0.995;
        bool clocked = (p_trigger & 2) == 0;
        f32 root_transposition = 1.0;
        ct_already_enveloped = clocked;

        if (clocked)
        {
            if ((p_trigger & 1) != 0)
            {
                cb_set_chord(p_harmonics);
                cb_sort();
                i32 pattern = hq_process(1, 0, p_timbre);
                arp_mode = pattern / 3;
                arp_range = 1 << (pattern % 3);
                arp_clock(cb_note_count[cb_chord_index()]);
                ct_envelope_state = 1.0;
            }
            f32 octave = cast(1 << arp_octave, f32);
            f32 note_f0 = f0 * cb_sorted_ratios[arp_note] * octave;
            root_transposition = octave;
            sq_render(0, note_f0, shape, size);
            for (i32 i = 0; (i < size); ++i) obuf[i] = osc[i];
        }
        else
        {
            cb_set_chord(p_harmonics);
            cb_compute_chord_inversion(p_timbre);
            cb_out_amplitudes[1] = -cb_out_amplitudes[1];
            cb_out_amplitudes[3] = -cb_out_amplitudes[3];
            for (i32 i = 0; (i < size); ++i) obuf[i] = 0.0;
            for (i32 v = 0; (v < 5); ++v)
            {
                sq_render(v, f0 * cb_out_ratios[v], shape, size);
                for (i32 j = 0; (j < size); ++j) obuf[j] = obuf[j] + osc[j] * cb_out_amplitudes[v];
            }
            for (i32 j = 0; (j < size); ++j) abuf[j] = osc[j];
        }

        nes_render(f0 * 0.5 * root_transposition, size);

        if (ct_envelope_shape != 2.0)
        {
            f32 eshape = fabs(ct_envelope_shape);
            f32 decay = 1.0 - 2.0 / sample_rate() * semitones_to_ratio(60.0 * eshape) * eshape;
            f32 aux_envelope_amount = constrain(ct_envelope_shape * 20.0, 0.0, 1.0);
            for (i32 i = 0; (i < size); ++i)
            {
                ct_aux_envelope_amount = ct_aux_envelope_amount + 0.01 * (aux_envelope_amount - ct_aux_envelope_amount);
                ct_envelope_state = ct_envelope_state * decay;
                obuf[i] = obuf[i] * ct_envelope_state;
                abuf[i] = abuf[i] * (1.0 + ct_aux_envelope_amount * (ct_envelope_state - 1.0));
            }
        }
    }
