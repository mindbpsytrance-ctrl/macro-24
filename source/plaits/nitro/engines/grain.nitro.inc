// plaits/dsp/engine/grain_engine.cc (Emilie Gillet, MIT): two grainlet oscillators (OUT,
// DC-blocked sum), Z oscillator (AUX).

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/grainlet_oscillator.nitro.inc@
@INCLUDE ../lib/z_oscillator.nitro.inc@

    void grain_init()
    {
        gr_init(0);
        gr_init(1);
        zo_init();
        op_init(0);
        op_init(1);
    }

    void grain_reset() { }

    void grain_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 root = p_note;
        f32 f0 = note_to_frequency(root);
        f32 f1 = note_to_frequency(24.0 + 84.0 * p_timbre);
        f32 ratio = semitones_to_ratio(-24.0 + 48.0 * p_harmonics);
        f32 carrier_bleed = p_harmonics < 0.5 ? 1.0 - 2.0 * p_harmonics : 0.0;
        f32 carrier_bleed_fixed = carrier_bleed * (2.0 - carrier_bleed);
        f32 carrier_shape = 0.33 + (p_morph - 0.33) * fmax(1.0 - f0 * 24.0, 0.0);

        gr_render(0, f0, f1, carrier_shape, carrier_bleed_fixed, size);
        for (i32 i = 0; (i < size); ++i) obuf[i] = osc[i];
        gr_render(1, f0, f1 * ratio, carrier_shape, carrier_bleed_fixed, size);
        op_set_g(0, tan_dirty(0.3 * f0));
        for (i32 i = 0; (i < size); ++i) obuf[i] = op_hp(0, obuf[i] + osc[i]);

        f32 cutoff = note_to_frequency(root + 96.0 * p_timbre);
        zo_render(f0, cutoff, p_morph, p_harmonics, size);
        op_set_g(1, tan_dirty(0.3 * f0));
        for (i32 i = 0; (i < size); ++i) abuf[i] = op_hp(1, osc[i]);
    }
