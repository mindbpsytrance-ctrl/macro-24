// plaits/dsp/engine/modal_engine.cc, physical_modelling/modal_voice.cc (Emilie Gillet, MIT):
// a 24-mode resonator, struck or bowed by dust. OUT = resonator, AUX = excitation.

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/resonator.nitro.inc@

    f32 md_harmonics_lp = 0.0;

    void modal_reset()
    {
        // ModalVoice::Init
        rsvf_init(24, 1);
        rs_init(0.015, 24);
    }

    void modal_init()
    {
        md_harmonics_lp = 0.0;
        modal_reset();
    }

    f32 md_dust(f32 frequency)
    {
        f32 inv_frequency = 1.0 / frequency;
        f32 u = rng_float();
        if (u < frequency) return u * inv_frequency;
        return 0.0;
    }

    void modal_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        for (i32 i = 0; (i < size); ++i)
        {
            obuf[i] = 0.0;
            abuf[i] = 0.0;
        }
        md_harmonics_lp = md_harmonics_lp + 0.01 * (p_harmonics - md_harmonics_lp);

        bool sustain = (p_trigger & 2) != 0;
        bool trigger = (p_trigger & 1) != 0;
        f32 accent = p_accent;
        f32 f0 = note_to_frequency(p_note);
        f32 structure = md_harmonics_lp;
        f32 brightness = p_timbre;
        f32 damping = p_morph;

        f32 density = brightness * brightness;
        brightness = brightness + 0.25 * accent * (1.0 - brightness);
        damping = damping + 0.25 * accent * (1.0 - damping);

        f32 kRange = sustain ? 36.0 : 60.0;
        f32 f = sustain ? 4.0 * f0 : 2.0 * f0;
        f32 cutoff = fmin(f * semitones_to_ratio((brightness * (2.0 - brightness) - 0.5) * kRange), 0.499);
        f32 q = sustain ? 0.7 : 1.5;

        if (sustain)
        {
            f32 dust_f = 0.00005 + 0.99995 * density * density;
            for (i32 i = 0; (i < size); ++i) temp[i] = md_dust(dust_f) * (4.0 - dust_f * 3.0) * accent;
        }
        else
        {
            for (i32 i = 0; (i < size); ++i) temp[i] = 0.0;
            if (trigger)
            {
                f32 attenuation = 1.0 - damping * 0.5;
                f32 amplitude = (0.12 + 0.08 * accent) * attenuation;
                temp[0] = amplitude * semitones_to_ratio(cutoff * cutoff * 24.0) / cutoff;
            }
        }
        rsvf_f[0] = cutoff;
        rsvf_q[0] = q;
        rsvf_gain[0] = 1.0;
        rsvf_process(24, 1, true, false, false, size);
        for (i32 i = 0; (i < size); ++i) abuf[i] = abuf[i] + temp[i];

        rs_process(f0, structure, brightness, damping, size);
    }
