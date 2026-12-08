// plaits/dsp/fx/ensemble.h (Emilie Gillet, MIT): FxEngine<1024, FORMAT_32_BIT> stereo chorus,
// one instance, in place on obuf (left) / abuf (right). Delay lines (511, 511): bases 0, 512.

    f32[1024] ens_buffer;
    i32 ens_write_ptr = 0;
    f32 ens_acc = 0.0;
    f32 ens_amount = 0.0;
    f32 ens_depth = 0.0;
    u32 ens_phase_1 = 0;
    u32 ens_phase_2 = 0;

    void ens_init()
    {
        ens_phase_1 = cast(0, u32);
        ens_phase_2 = cast(0, u32);
    }

    void ens_reset()
    {
        for (i32 i = 0; (i < 1024); ++i) ens_buffer[i] = 0.0;
        ens_write_ptr = 0;
    }


    void ens_interpolate(i32 base, f32 offset, f32 scale)
    {
        i32 offset_integral = cast(offset, i32);
        f32 offset_fractional = offset - cast(offset_integral, f32);
        f32 a = ens_buffer[(ens_write_ptr + offset_integral + base) & 1023];
        f32 b = ens_buffer[(ens_write_ptr + offset_integral + base + 1) & 1023];
        f32 x = a + (b - a) * offset_fractional;
        ens_acc = ens_acc + x * scale;
    }

    void ens_process(i32 size)
    {
        u32 one_third = cast(1417339207, u32);
        u32 two_third = cast(1417339208, u32) + one_third;   // 2834678415
        for (i32 i = 0; (i < size); ++i)
        {
            ens_write_ptr = ens_write_ptr - 1;
            if (ens_write_ptr < 0) ens_write_ptr = ens_write_ptr + 1024;
            ens_acc = 0.0;
            f32 dry_amount = 1.0 - ens_amount * 0.5;

            ens_phase_1 = ens_phase_1 + cast(67289, u32);
            ens_phase_2 = ens_phase_2 + cast(589980, u32);
            f32 slow_0 = sine_raw(ens_phase_1);
            f32 slow_120 = sine_raw(ens_phase_1 + one_third);
            f32 slow_240 = sine_raw(ens_phase_1 + two_third);
            f32 fast_0 = sine_raw(ens_phase_2);
            f32 fast_120 = sine_raw(ens_phase_2 + one_third);
            f32 fast_240 = sine_raw(ens_phase_2 + two_third);

            f32 a = ens_depth * 160.0;
            f32 b = ens_depth * 16.0;
            f32 mod_1 = slow_0 * a + fast_0 * b;
            f32 mod_2 = slow_120 * a + fast_120 * b;
            f32 mod_3 = slow_240 * a + fast_240 * b;

            ens_acc = ens_acc + obuf[i] * 1.0;
            ens_buffer[ens_write_ptr & 1023] = ens_acc;
            ens_acc = 0.0;
            ens_acc = ens_acc + abuf[i] * 1.0;
            ens_buffer[(ens_write_ptr + 512) & 1023] = ens_acc;
            ens_acc = 0.0;

            ens_interpolate(0, mod_1 + 192.0, 0.33);
            ens_interpolate(0, mod_2 + 192.0, 0.33);
            ens_interpolate(512, mod_3 + 192.0, 0.33);
            f32 wet = ens_acc;
            ens_acc = 0.0;
            obuf[i] = wet * ens_amount + obuf[i] * dry_amount;

            ens_interpolate(512, mod_1 + 192.0, 0.33);
            ens_interpolate(512, mod_2 + 192.0, 0.33);
            ens_interpolate(0, mod_3 + 192.0, 0.33);
            wet = ens_acc;
            ens_acc = 0.0;
            abuf[i] = wet * ens_amount + abuf[i] * dry_amount;
        }
    }
