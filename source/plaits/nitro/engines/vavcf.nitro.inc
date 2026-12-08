// plaits/dsp/engine2/virtual_analog_vcf_engine.cc (Emilie Gillet, MIT): variable-shape
// oscillator + sub through a two-stage SVF. OUT = low-pass, AUX = high-pass.

@INCLUDE ../lib/stmlib_filter.nitro.inc@
@INCLUDE ../lib/variable_shape_oscillator.nitro.inc@

    f32 vcf_previous_sub_gain = 0.0;
    f32 vcf_previous_cutoff = 0.0;
    f32 vcf_previous_stage2_gain = 0.0;
    f32 vcf_previous_q = 0.0;
    f32 vcf_previous_gain = 0.0;

    void vavcf_init()
    {
        vs_init(0);
        vs_init(1);
        svf_init(0);
        svf_init(1);
        vcf_previous_sub_gain = 0.0;
        vcf_previous_cutoff = 0.0;
        vcf_previous_stage2_gain = 0.0;
        vcf_previous_q = 0.0;
        vcf_previous_gain = 0.0;
    }

    void vavcf_reset() { }

    void vavcf_render(f32 p_note, f32 p_timbre, f32 p_morph, f32 p_harmonics, f32 p_accent, i32 p_trigger, i32 size)
    {
        f32 f0 = note_to_frequency(p_note);
        f32 shape = constrain((p_morph - 0.25) * 2.0 + 0.5, 0.5, 1.0);
        f32 pw = (p_morph - 0.5) * 2.0 + 0.5;
        if (p_morph > 0.75) pw = 2.5 - p_morph * 2.0;
        pw = constrain(pw, 0.5, 0.98);
        f32 sub_gain = fmax(fabs(p_morph - 0.5) - 0.3, 0.0) * 5.0;

        vs_render(0, false, 0.0, f0, pw, shape, size);
        for (i32 i = 0; (i < size); ++i) obuf[i] = osc[i];
        vs_render(1, false, 0.0, f0 * 0.501, 0.5, 1.0, size);
        for (i32 i = 0; (i < size); ++i) abuf[i] = osc[i];

        f32 cutoff_target = f0 * semitones_to_ratio((p_timbre - 0.2) * 120.0);
        f32 stage2_gain_target = constrain(1.0 - (p_harmonics - 0.4) * 4.0, 0.0, 1.0);
        f32 resonance = 2.667 * fmax(fabs(p_harmonics - 0.5) - 0.125, 0.0);
        f32 resonance_sqr = resonance * resonance;
        f32 q_target = resonance_sqr * resonance_sqr * 48.0;
        f32 gain_target = constrain((p_harmonics - 0.7) + 0.85, 0.7 - resonance_sqr * 0.3, 1.0);

        f32 fsize = cast(size, f32);
        f32 sgm = vcf_previous_sub_gain;
        f32 sgm_inc = (sub_gain - sgm) / fsize;
        f32 cm = vcf_previous_cutoff;
        f32 cm_inc = (cutoff_target - cm) / fsize;
        f32 s2m = vcf_previous_stage2_gain;
        f32 s2m_inc = (stage2_gain_target - s2m) / fsize;
        f32 qm = vcf_previous_q;
        f32 qm_inc = (q_target - qm) / fsize;
        f32 gm = vcf_previous_gain;
        f32 gm_inc = (gain_target - gm) / fsize;

        for (i32 i = 0; (i < size); ++i)
        {
            cm = cm + cm_inc;
            f32 cutoff = fmin(cm, 0.25);
            qm = qm + qm_inc;
            f32 q = qm;
            s2m = s2m + s2m_inc;
            f32 stage2_gain = s2m;
            f32 g = tan_fast(cutoff);
            svf_set_g_q(0, g, 0.5 + q);
            svf_set_g_q(1, g, 0.5 + 0.025 * q);
            gm = gm + gm_inc;
            f32 gain = gm;
            sgm = sgm + sgm_inc;
            f32 input = soft_clip((obuf[i] + abuf[i] * sgm) * gain);
            svf_tick(0, input);
            f32 lp = svf_lp;
            f32 hp = svf_hp;
            lp = soft_clip(lp * gain);
            svf_tick(1, lp);
            lp = lp + stage2_gain * (soft_clip(svf_lp) - lp);
            obuf[i] = lp;
            abuf[i] = soft_clip(hp * gain);
        }
        vcf_previous_sub_gain = sgm;
        vcf_previous_cutoff = cm;
        vcf_previous_stage2_gain = s2m;
        vcf_previous_q = qm;
        vcf_previous_gain = gm;
    }
