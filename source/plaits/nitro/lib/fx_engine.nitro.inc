// plaits/dsp/fx/fx_engine.h (Emilie Gillet, MIT): FxEngine<8192, FORMAT_12_BIT>, one instance
// (Plaits' engines share their RAM, so the diffuser and the ensemble can share it too).
// The Context is the fx_acc / fx_previous_read / fx_lfo_value members; delay lines are given
// as (base, length) computed from the Reserve<> chain. Samples are stored as the clipped
// int16 value (Compress), kept in i32 cells.

    i32[8192] fx_buffer;
    i32 fx_write_ptr = 0;
    f32 fx_acc = 0.0;
    f32 fx_previous_read = 0.0;
    f32[2] fx_lfo_value;
    // stmlib CosineOscillator (approximate) x2
    f32[2] fx_lfo_y1;
    f32[2] fx_lfo_y0;
    f32[2] fx_lfo_iir;
    f32[2] fx_lfo_initial;

    void fx_clear()
    {
        for (i32 i = 0; (i < 8192); ++i) fx_buffer[i] = 0;
        fx_write_ptr = 0;
    }

    void fx_set_lfo_frequency(i32 k, f32 frequency_in)
    {
        f32 frequency = frequency_in * 32.0;
        f32 sign = 16.0;
        frequency = frequency - 0.25;
        if (frequency < 0.0)
        {
            frequency = -frequency;
        }
        else
        {
            if (frequency > 0.5) frequency = frequency - 0.5;
            else sign = -16.0;
        }
        fx_lfo_iir[k] = sign * frequency * (1.0 - 2.0 * frequency);
        fx_lfo_initial[k] = fx_lfo_iir[k] * 0.25;
        fx_lfo_y1[k] = fx_lfo_initial[k];
        fx_lfo_y0[k] = 0.5;
    }

    f32 fx_lfo_next(i32 k)
    {
        f32 t = fx_lfo_y0[k];
        fx_lfo_y0[k] = fx_lfo_iir[k] * fx_lfo_y0[k] - fx_lfo_y1[k];
        fx_lfo_y1[k] = t;
        return t + 0.5;
    }

    void fx_start()
    {
        fx_write_ptr = fx_write_ptr - 1;
        if (fx_write_ptr < 0) fx_write_ptr = fx_write_ptr + 8192;
        fx_acc = 0.0;
        fx_previous_read = 0.0;
        if ((fx_write_ptr & 31) == 0)
        {
            fx_lfo_value[0] = fx_lfo_next(0);
            fx_lfo_value[1] = fx_lfo_next(1);
        }
        else
        {
            fx_lfo_value[0] = fx_lfo_y1[0] + 0.5;
            fx_lfo_value[1] = fx_lfo_y1[1] + 0.5;
        }
    }

    f32 fx_decompress(i32 v) { return cast(v, f32) / 4096.0; }
    i32 fx_compress(f32 v)
    {
        i32 x = cast(v * 4096.0, i32);
        if (x < -32768) return -32768;
        if (x > 32767) return 32767;
        return x;
    }

    // Read(d TAIL, scale) / Read(d, offset, scale)
    void fx_read(i32 address, f32 scale)
    {
        f32 r = fx_decompress(fx_buffer[(fx_write_ptr + address) & 8191]);
        fx_previous_read = r;
        fx_acc = fx_acc + r * scale;
    }
    void fx_read_tail(i32 base, i32 length, f32 scale) { fx_read(base + length - 1, scale); }
    void fx_write(i32 address, f32 scale)
    {
        fx_buffer[(fx_write_ptr + address) & 8191] = fx_compress(fx_acc);
        fx_acc = fx_acc * scale;
    }
    void fx_write_all_pass(i32 address, f32 scale)
    {
        fx_write(address, scale);
        fx_acc = fx_acc + fx_previous_read;
    }
    void fx_interpolate(i32 base, f32 offset_in, f32 scale)
    {
        f32 offset = offset_in;
        i32 offset_integral = cast(offset, i32);
        f32 offset_fractional = offset - cast(offset_integral, f32);
        f32 a = fx_decompress(fx_buffer[(fx_write_ptr + offset_integral + base) & 8191]);
        f32 b = fx_decompress(fx_buffer[(fx_write_ptr + offset_integral + base + 1) & 8191]);
        f32 x = a + (b - a) * offset_fractional;
        fx_previous_read = x;
        fx_acc = fx_acc + x * scale;
    }
    void fx_interpolate_lfo(i32 base, f32 offset, i32 lfo, f32 amplitude, f32 scale)
    {
        fx_interpolate(base, offset + amplitude * fx_lfo_value[lfo], scale);
    }
