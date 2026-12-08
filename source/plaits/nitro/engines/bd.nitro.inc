// plaits/dsp/engine/bass_drum_engine.cc, fx/overdrive.h (Emilie Gillet, MIT):
// analog kick + overdrive (OUT), synthetic kick (AUX).

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/analog_bass_drum.nitro.inc@
@INCLUDE ../lib/synthetic_bass_drum.nitro.inc@

    f32 od_pre_gain = 0.0;
    f32 od_post_gain = 0.0;

    void bd_init()
    {
        abd_init();
        sbd_init();
        od_pre_gain = 0.0;
        od_post_gain = 0.0;
    }

    void bd_reset() { }

    void od_process(f32 drive, i32 size)
    {
        f32 drive_2 = drive * drive;
        f32 pre_gain_a = drive * 0.5;
        f32 pre_gain_b = drive_2 * drive_2 * drive * 24.0;
        f32 pre_gain = pre_gain_a + (pre_gain_b - pre_gain_a) * drive_2;
        f32 drive_squashed = drive * (2.0 - drive);
        f32 post_gain = 1.0 / soft_clip(0.33 + drive_squashed * (pre_gain - 0.33));
        f32 fsize = cast(size, f32);
        f32 pr = od_pre_gain;
        f32 pr_inc = (pre_gain - pr) / fsize;
        f32 po = od_post_gain;
        f32 po_inc = (post_gain - po) / fsize;
        for (i32 i = 0; (i < size); ++i)
        {
            pr = pr + pr_inc;
            f32 pre = pr * obuf[i];
            po = po + po_inc;
            obuf[i] = soft_clip(pre) * po;
        }
        od_pre_gain = pr;
        od_post_gain = po;
    }

    void bd_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 attack_fm_amount = fmin(p_harmonics * 4.0, 1.0);
        f32 self_fm_amount = fmax(fmin(p_harmonics * 4.0 - 1.0, 1.0), 0.0);
        f32 drive = fmax(p_harmonics * 2.0 - 1.0, 0.0) * fmax(1.0 - 16.0 * f0, 0.0);
        bool sustain = (p_trigger & 2) != 0;
        bool trigger = (p_trigger & 1) != 0;

        abd_render(sustain, trigger, p_accent, f0, p_timbre, p_morph, attack_fm_amount, self_fm_amount, size);
        od_process(0.5 + 0.5 * drive, size);
        sbd_render(sustain, trigger, p_accent, f0, p_timbre, p_morph,
                   sustain ? p_harmonics : 0.4 - 0.25 * p_morph * p_morph,
                   fmin(p_harmonics * 2.0, 1.0), fmax(p_harmonics * 2.0 - 1.0, 0.0), size);
    }
