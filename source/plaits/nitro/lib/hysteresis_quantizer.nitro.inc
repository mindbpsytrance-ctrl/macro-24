// stmlib/dsp/hysteresis_quantizer.h (Emilie Gillet, MIT): HysteresisQuantizer2, up to 5 instances.

    i32[5] hq_num_steps;
    f32[5] hq_hysteresis;
    f32[5] hq_scale;
    f32[5] hq_offset;
    i32[5] hq_value;

    void hq_init(i32 k, i32 num_steps, f32 hysteresis, bool symmetric)
    {
        hq_num_steps[k] = num_steps;
        hq_hysteresis[k] = hysteresis;
        hq_scale[k] = cast(symmetric ? num_steps - 1 : num_steps, f32);
        hq_offset[k] = symmetric ? 0.0 : -0.5;
        hq_value[k] = 0;
    }

    i32 hq_process(i32 k, i32 base, f32 value_in)
    {
        f32 value = value_in * hq_scale[k];
        value = value + hq_offset[k];
        value = value + cast(base, f32);
        f32 hysteresis_sign = value > cast(hq_value[k], f32) ? -1.0 : 1.0;
        i32 q = cast(value + hysteresis_sign * hq_hysteresis[k] + 0.5, i32);
        if (q < 0) q = 0;
        if (q > hq_num_steps[k] - 1) q = hq_num_steps[k] - 1;
        hq_value[k] = q;
        return q;
    }
