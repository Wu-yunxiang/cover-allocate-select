#include <math.h>

double bms_ctrl_local(double v_cell1, double v_cell2, double v_cell3, double pack_temp, double pack_current, double soc, int balance_req, double fault_hist, double mode, double alarm_thresh) {
    double cmd = 0.0, derate = 1.0, status = 0.0;
    if (fault_hist > 3.0) return -100.0;
    if (soc < 0.0 || soc > 100.0) return -99.0;
    if (pack_temp < -20.0 || pack_temp > 80.0) return -98.0;
    if (mode < 0.5) { cmd = 0.0; status = 1.0; }
    else if (mode < 1.5) {
        double max_v = fmax(v_cell1, fmax(v_cell2, v_cell3));
        double min_v = fmin(v_cell1, fmin(v_cell2, v_cell3));
        if (max_v - min_v > 0.15 && balance_req == 1) { cmd = 0.5; status = 2.0; }
        else if (max_v > 4.2) { cmd = -2.0; derate = 0.8; status = 3.0; }
        else if (min_v < 2.8) { cmd = 1.0; derate = 0.6; status = 4.0; }
        else { cmd = 0.0; status = 5.0; }
    } else {
        if (pack_temp > 60.0) derate = 0.4;
        else if (pack_temp > 45.0) derate = 0.7;
        else if (pack_temp < 0.0) derate = 0.5;
        double base_current = pack_current * derate;
        if (soc < 20.0) base_current *= 0.5;
        else if (soc < 50.0) base_current *= 0.8;
        if (base_current > alarm_thresh) cmd = alarm_thresh;
        else if (base_current < -alarm_thresh) cmd = -alarm_thresh;
        else cmd = base_current;
        status = 6.0;
    }
    if (cmd > 10.0) cmd = 10.0;
    else if (cmd < -10.0) cmd = -10.0;
    return cmd * 10.0 + status + derate;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8, double x9) {
    return bms_ctrl_local(x0, x1, x2, x3, x4, x5, (int)x6, x7, x8, x9);
}
#ifdef __cplusplus
}
#endif