// plaits/dsp/engine/snare_drum_engine.cc (Emilie Gillet, MIT): analog snare (OUT),
// synthetic snare (AUX).

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/analog_snare_drum.nitro.inc@
@INCLUDE ../lib/synthetic_snare_drum.nitro.inc@

    void sd_init()
    {
        asd_init();
        ssd_init();
    }

    void sd_reset() { }

    void sd_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        bool sustain = (p_trigger & 2) != 0;
        bool trigger = (p_trigger & 1) != 0;
        asd_render(sustain, trigger, p_accent, f0, p_timbre, p_morph, p_harmonics, size);
        ssd_render(sustain, trigger, p_accent, f0, p_timbre, p_morph, p_harmonics, size);
    }
