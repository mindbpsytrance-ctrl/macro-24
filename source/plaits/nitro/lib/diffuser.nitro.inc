// plaits/dsp/fx/diffuser.h (Emilie Gillet, MIT). Delay lines (Reserve chain 126, 180, 269,
// 444, 1653, 2010, 3411): bases 0, 127, 308, 578, 1023, 2677, 4688.

@INCLUDE fx_engine.nitro.inc@

    f32 df_lp_decay = 0.0;

    void df_init()
    {
        fx_set_lfo_frequency(0, 0.3 / sample_rate());   // upstream: 0.3f / 48000.0f
        df_lp_decay = 0.0;
    }

    void df_reset() { fx_clear(); }

    // In place on obuf.
    void df_process(f32 amount, f32 rt, i32 size)
    {
        f32 kap = 0.625;
        f32 klp = 0.75;
        f32 lp = df_lp_decay;
        for (i32 i = 0; (i < size); ++i)
        {
            fx_start();
            fx_acc = fx_acc + obuf[i];
            fx_read_tail(0, 126, kap);
            fx_write_all_pass(0, -kap);
            fx_read_tail(127, 180, kap);
            fx_write_all_pass(127, -kap);
            fx_read_tail(308, 269, kap);
            fx_write_all_pass(308, -kap);
            fx_interpolate_lfo(578, 400.0, 0, 43.0, kap);
            fx_write_all_pass(578, -kap);
            fx_interpolate_lfo(4688, 3070.0, 0, 340.0, rt);
            lp = lp + klp * (fx_acc - lp);
            fx_acc = lp;
            fx_read_tail(1023, 1653, -kap);
            fx_write_all_pass(1023, kap);
            fx_read_tail(2677, 2010, kap);
            fx_write_all_pass(2677, -kap);
            fx_write(4688, 2.0);
            f32 wet = fx_acc;
            fx_acc = 0.0;
            obuf[i] = obuf[i] + amount * (wet - obuf[i]);
        }
        df_lp_decay = lp;
    }
