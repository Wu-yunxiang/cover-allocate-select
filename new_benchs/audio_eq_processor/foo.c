#include <math.h>

double audio_eq_processor_local(double input, double freq_low, double freq_mid, double freq_high, double gain_l, double gain_m, double gain_h, int bypass) {
    double output = input;
    if (bypass) return output;
    if (freq_low < 20.0 || freq_high > 20000.0) return 0.0;
    double band = 0.0;
    if (input < freq_low) band = 1.0;
    else if (input < freq_mid) band = 2.0;
    else if (input < freq_high) band = 3.0;
    else band = 4.0;
    double gain = 1.0;
    if (band == 1.0) gain = gain_l;
    else if (band == 2.0) gain = gain_m;
    else if (band == 3.0) gain = gain_h;
    output *= gain;
    if (output > 1.0) output = 1.0;
    else if (output < -1.0) output = -1.0;
    if (gain_l > 2.0 && gain_h > 2.0) output *= 0.8;
    return output;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7) {
    return audio_eq_processor_local(x0, x1, x2, x3, x4, x5, x6, (int)x7);
}
#ifdef __cplusplus
}
#endif