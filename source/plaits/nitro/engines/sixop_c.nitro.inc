// Six-op FM with factory bank 2 (engine 4).
@INCLUDE sixop.nitro.inc@
    void sixop_c_init() { sixop_init(); sixop_load_user_data(2); }
    void sixop_c_reset() { sixop_reset(); }
    void sixop_c_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        sixop_render(p_note, p_timbre, p_morph, p_harmonics, p_accent, p_trigger, size);
    }
