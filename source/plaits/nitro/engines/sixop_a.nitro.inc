// Six-op FM with factory bank 0 (engine 2).
@INCLUDE sixop.nitro.inc@
    void sixop_a_init() { sixop_init(); sixop_load_user_data(0); }
    void sixop_a_reset() { sixop_reset(); }
    void sixop_a_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        sixop_render(p_note, p_timbre, p_morph, p_harmonics, p_accent, p_trigger, size);
    }
