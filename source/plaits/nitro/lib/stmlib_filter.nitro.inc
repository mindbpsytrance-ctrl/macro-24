// stmlib/dsp/filter.h (Emilie Gillet, MIT): frequency warping approximations and OnePole
// (up to 8 instances). Constants are the float values the C++ computes in double
// (3.736e-01f * M_PI * M_PI * M_PI, ...), printed to 9 significant digits.

    const f32 kPiF = 3.14159274;

    f32 tan_dirty(f32 f) { return f * (kPiF + 11.5839453 * f * f); }
    f32 tan_fast(f32 f)
    {
        f32 f2 = f * f;
        return f * (kPiF + f2 * (10.1080465 + 55.7873878 * f2));
    }
    f32 tan_accurate(f32 f)
    {
        f32 f2 = f * f;
        return f * (kPiF + f2 * (10.3353662 + f2 * (40.8206978 + f2 * (161.205307 + f2 * (86.4620361 + f2 * 2799.88354)))));
    }

    f32[8] op_g;
    f32[8] op_gi;
    f32[8] op_state;

    void op_init(i32 k)
    {
        op_g[k] = tan_dirty(0.01);
        op_gi[k] = 1.0 / (1.0 + op_g[k]);
        op_state[k] = 0.0;
    }
    void op_set_g(i32 k, f32 g)
    {
        op_g[k] = g;
        op_gi[k] = 1.0 / (1.0 + g);
    }
    f32 op_lp(i32 k, f32 in)
    {
        f32 lp = (op_g[k] * in + op_state[k]) * op_gi[k];
        op_state[k] = op_g[k] * (in - lp) + lp;
        return lp;
    }
    f32 op_hp(i32 k, f32 in) { return in - op_lp(k, in); }

    // ---- Svf (up to 10 instances). svf_tick runs one sample and leaves hp / bp / lp in
    // svf_hp, svf_bp, svf_lp. ----
    f32[10] svf_g;
    f32[10] svf_r;
    f32[10] svf_h;
    f32[10] svf_state_1;
    f32[10] svf_state_2;
    f32 svf_hp = 0.0;
    f32 svf_bp = 0.0;
    f32 svf_lp = 0.0;

    void svf_set_g_r_h(i32 k, f32 g, f32 r, f32 h)
    {
        svf_g[k] = g;
        svf_r[k] = r;
        svf_h[k] = h;
    }
    void svf_set_g_r(i32 k, f32 g, f32 r)
    {
        svf_g[k] = g;
        svf_r[k] = r;
        svf_h[k] = 1.0 / (1.0 + r * g + g * g);
    }
    // set_g_q, and set_f_q<approximation> with g = tan_<approximation>(f)
    void svf_set_g_q(i32 k, f32 g, f32 resonance)
    {
        svf_g[k] = g;
        f32 r = 1.0 / resonance;
        svf_r[k] = r;
        svf_h[k] = 1.0 / (1.0 + r * g + g * g);
    }
    void svf_reset(i32 k)
    {
        svf_state_1[k] = 0.0;
        svf_state_2[k] = 0.0;
    }
    void svf_init(i32 k)
    {
        svf_set_g_q(k, tan_dirty(0.01), 100.0);
        svf_reset(k);
    }
    void svf_tick(i32 k, f32 in)
    {
        f32 g = svf_g[k];
        f32 s1 = svf_state_1[k];
        f32 s2 = svf_state_2[k];
        f32 hp = (in - svf_r[k] * s1 - g * s1 - s2) * svf_h[k];
        f32 bp = g * hp + s1;
        svf_state_1[k] = g * hp + bp;
        f32 lp = g * bp + s2;
        svf_state_2[k] = g * bp + lp;
        svf_hp = hp;
        svf_bp = bp;
        svf_lp = lp;
    }

    // ---- NaiveSvf (up to 2 instances), set_f_q<FREQUENCY_DIRTY> and Process<LOW_PASS> ----
    f32[2] nsvf_f;
    f32[2] nsvf_damp;
    f32[2] nsvf_lp;
    f32[2] nsvf_bp;

    void nsvf_set_f_q_dirty(i32 k, f32 f_in, f32 resonance)
    {
        f32 f = f_in < 0.158 ? f_in : 0.158;
        nsvf_f[k] = 2.0 * kPiF * f;
        nsvf_damp[k] = 1.0 / resonance;
    }
    void nsvf_init(i32 k)
    {
        nsvf_set_f_q_dirty(k, 0.01, 100.0);
        nsvf_lp[k] = 0.0;
        nsvf_bp[k] = 0.0;
    }
    f32 nsvf_lowpass(i32 k, f32 in)
    {
        f32 bp_normalized = nsvf_bp[k] * nsvf_damp[k];
        f32 notch = in - bp_normalized;
        nsvf_lp[k] = nsvf_lp[k] + nsvf_f[k] * nsvf_bp[k];
        f32 hp = notch - nsvf_lp[k];
        nsvf_bp[k] = nsvf_bp[k] + nsvf_f[k] * hp;
        return nsvf_lp[k];
    }
