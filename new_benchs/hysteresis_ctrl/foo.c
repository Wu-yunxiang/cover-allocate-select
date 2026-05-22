#include <math.h>

static double clamp(double v, double min, double max) { return (v < min) ? min : (v > max) ? max : v; }

double hysteresis_ctrl_local(double current, double setpoint, double hyst, double rate_lim, double fault_thresh, int mode) {
    double error = setpoint - current;
    double output = 0.0;
    if (mode == 0) return 0.0;
    if (mode == 2) return setpoint * 0.5;
    if (fabs(current) > fault_thresh) return -999.0;
    if (mode == 1) {
        if (error > hyst) output = 1.0;
        else if (error < -hyst) output = -1.0;
        else output = 0.0;
    } else if (mode == 3) {
        double abs_err = fabs(error);
        if (abs_err < hyst * 0.5) output = 0.0;
        else if (abs_err < hyst) output = error / hyst;
        else output = (error > 0) ? 1.0 : -1.0;
    } else {
        if (error > hyst * 2.0) output = 1.0;
        else if (error < -hyst * 2.0) output = -1.0;
        else output = error / (hyst * 2.0);
    }
    double delta = output * rate_lim;
    return clamp(delta, -rate_lim, rate_lim);
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return hysteresis_ctrl_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif