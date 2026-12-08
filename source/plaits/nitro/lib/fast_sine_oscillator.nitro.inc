// plaits/dsp/oscillator/sine_oscillator.h (Emilie Gillet, MIT): FastSineOscillator (magic
// circle), up to 8 instances. fs_render_add adds amplitude * x to abuf (to_aux) or obuf.

    f32[8] fs_x;
    f32[8] fs_y;
    f32[8] fs_epsilon;
    f32[8] fs_amplitude;

    void fs_init(i32 k)
    {
        fs_x[k] = 1.0;
        fs_y[k] = 0.0;
        fs_epsilon[k] = 0.0;
        fs_amplitude[k] = 0.0;
    }

    f32 fast_2_sin(f32 f)
    {
        f32 f_pi = f * 3.14159274;
        return f_pi * (2.0 - (2.0 * 0.96 / 6.0) * f_pi * f_pi);
    }

    void fs_render_add(i32 k, f32 frequency_in, f32 amplitude_in, bool to_aux, i32 size)
    {
        f32 frequency = frequency_in;
        f32 amplitude = amplitude_in;
        if (frequency >= 0.25)
        {
            frequency = 0.25;
            amplitude = 0.0;
        }
        else
        {
            amplitude = amplitude * (1.0 - frequency * 4.0);
        }
        f32 fsize = cast(size, f32);
        f32 e = fs_epsilon[k];
        f32 e_inc = (fast_2_sin(frequency) - e) / fsize;
        f32 am = fs_amplitude[k];
        f32 am_inc = (amplitude - am) / fsize;
        f32 x = fs_x[k];
        f32 y = fs_y[k];
        f32 norm = x * x + y * y;
        if (norm <= 0.5 || norm >= 2.0)
        {
            f32 scale = fast_rsqrt_carmack(norm);
            x = x * scale;
            y = y * scale;
        }
        for (i32 i = 0; (i < size); ++i)
        {
            e = e + e_inc;
            x = x + e * y;
            y = y - e * x;
            am = am + am_inc;
            if (to_aux) abuf[i] = abuf[i] + am * x;
            else obuf[i] = obuf[i] + am * x;
        }
        fs_x[k] = x;
        fs_y[k] = y;
        fs_epsilon[k] = e;
        fs_amplitude[k] = am;
    }

    // RenderQuadrature(frequency, amplitude, x, y, size): x -> temp, y -> osc.
    void fs_render_quadrature(i32 k, f32 frequency_in, f32 amplitude_in, i32 size)
    {
        f32 frequency = frequency_in;
        f32 amplitude = amplitude_in;
        if (frequency >= 0.25)
        {
            frequency = 0.25;
            amplitude = 0.0;
        }
        else
        {
            amplitude = amplitude * (1.0 - frequency * 4.0);
        }
        f32 fsize = cast(size, f32);
        f32 e = fs_epsilon[k];
        f32 e_inc = (fast_2_sin(frequency) - e) / fsize;
        f32 am = fs_amplitude[k];
        f32 am_inc = (amplitude - am) / fsize;
        f32 x = fs_x[k];
        f32 y = fs_y[k];
        f32 norm = x * x + y * y;
        if (norm <= 0.5 || norm >= 2.0)
        {
            f32 scale = fast_rsqrt_carmack(norm);
            x = x * scale;
            y = y * scale;
        }
        for (i32 i = 0; (i < size); ++i)
        {
            e = e + e_inc;
            x = x + e * y;
            y = y - e * x;
            am = am + am_inc;
            temp[i] = x * am;
            osc[i] = y * am;
        }
        fs_x[k] = x;
        fs_y[k] = y;
        fs_epsilon[k] = e;
        fs_amplitude[k] = am;
    }
