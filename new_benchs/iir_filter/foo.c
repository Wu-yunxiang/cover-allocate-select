double iir_filter_step_local(double b0, double b1, double b2, double a1, double a2, double in_max, double in_min, double out_max, double out_min, double z1, double z2, int initialized, double input) {
    double output;
    if (!initialized) { z1 = 0.0; z2 = 0.0; }
    if (input > in_max) input = in_max;
    else if (input < in_min) input = in_min;
    output = b0 * input + z1;
    z1 = b1 * input - a1 * output + z2;
    z2 = b2 * input - a2 * output;
    if (output > out_max) return out_max;
    else if (output < out_min) return out_min;
    return output;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8, double x9, double x10, double x11, double x12) {
    return iir_filter_step_local(x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, (int)x11, x12);
}
#ifdef __cplusplus
}
#endif