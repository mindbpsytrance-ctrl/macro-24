// plaits/dsp/oscillator/wavetable_oscillator.h (Emilie Gillet, MIT): WavetableOscillator<128, 15>
// (approximate scale, high-frequency attenuation) over 15 waves of wav_integrated_waves whose
// offsets are in wo_waves. Up to 5 instances. wo_render adds to abuf (to_aux) or obuf.

    f32[5] wo_phase;
    f32[5] wo_frequency;
    f32[5] wo_amplitude;
    f32[5] wo_waveform;
    f32[5] wo_lp;
    f32[5] wo_diff_lp;
    f32[5] wo_diff_previous;
    i32[16] wo_waves;

    void wo_init(i32 k)
    {
        wo_phase[k] = 0.0;
        wo_frequency[k] = 0.0;
        wo_amplitude[k] = 0.0;
        wo_waveform[k] = 0.0;
        wo_lp[k] = 0.0;
        wo_diff_lp[k] = 0.0;
        wo_diff_previous[k] = 0.0;
    }

    void wo_render(i32 k, f32 frequency_in, f32 amplitude_in, f32 waveform_in, bool to_aux, i32 size)
    {
        f32 frequency = constrain(frequency_in, 0.0000001, kMaxFrequency);
        f32 amplitude = amplitude_in * (1.0 - 2.0 * frequency);
        amplitude = amplitude * (1.0 / (frequency * 131072.0));

        f32 fsize = cast(size, f32);
        f32 fm = wo_frequency[k];
        f32 fm_inc = (frequency - fm) / fsize;
        f32 am = wo_amplitude[k];
        f32 am_inc = (amplitude - am) / fsize;
        f32 wm = wo_waveform[k];
        f32 wm_inc = (waveform_in * (15.0 - 1.0001) - wm) / fsize;

        f32 lp = wo_lp[k];
        f32 phase = wo_phase[k];
        f32 diff_lp = wo_diff_lp[k];
        f32 diff_previous = wo_diff_previous[k];
        for (i32 i = 0; (i < size); ++i)
        {
            fm = fm + fm_inc;
            f32 f0 = fm;
            f32 cutoff = fmin(128.0 * f0, 1.0);
            phase = phase + f0;
            if (phase >= 1.0) phase = phase - 1.0;
            wm = wm + wm_inc;
            f32 waveform = wm;
            i32 waveform_integral = cast(waveform, i32);
            f32 waveform_fractional = waveform - cast(waveform_integral, f32);
            f32 p = phase * 128.0;
            i32 p_integral = cast(p, i32);
            f32 p_fractional = p - cast(p_integral, f32);

            i32 b0 = wo_waves[waveform_integral] + p_integral;
            f32 a0w = cast(wav_integrated_waves[b0], f32);
            f32 x0 = a0w + (cast(wav_integrated_waves[b0 + 1], f32) - a0w) * p_fractional;
            i32 b1 = wo_waves[waveform_integral + 1] + p_integral;
            f32 a1w = cast(wav_integrated_waves[b1], f32);
            f32 x1 = a1w + (cast(wav_integrated_waves[b1 + 1], f32) - a1w) * p_fractional;

            f32 s = (x0 + (x1 - x0) * waveform_fractional) * 1.0;
            diff_lp = diff_lp + cutoff * ((s - diff_previous) - diff_lp);
            diff_previous = s;
            lp = lp + cutoff * (diff_lp - lp);
            am = am + am_inc;
            if (to_aux) abuf[i] = abuf[i] + am * lp;
            else obuf[i] = obuf[i] + am * lp;
        }
        wo_lp[k] = lp;
        wo_phase[k] = phase;
        wo_frequency[k] = fm;
        wo_amplitude[k] = am;
        wo_waveform[k] = wm;
        wo_diff_lp[k] = diff_lp;
        wo_diff_previous[k] = diff_previous;
    }
