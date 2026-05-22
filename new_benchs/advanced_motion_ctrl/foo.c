#include <math.h>
double motion_ctrl_local(double pos_err, double vel_err, double acc_limit, double vel_limit, double ff_gain, double mode, double fault_flag, double temp, double battery) {
    double output = 0.0, kp = 1.0, ki = 0.1, kd = 0.05, ff = 0.0;
    if (fault_flag > 0.5) return -999.0;
    if (battery < 10.0 || temp > 85.0) return -888.0;
    double derate = 1.0;
    if (temp > 70.0) derate = 0.8; else if (temp > 60.0) derate = 0.9;
    if (battery < 30.0) derate *= 0.7; else if (battery < 50.0) derate *= 0.85;
    if (mode < 0.5) { kp = 0.5; ki = 0.0; kd = 0.0; }
    else if (mode < 1.5) { kp = 1.0; ki = 0.1; kd = 0.05; ff = ff_gain; }
    else if (mode < 2.5) { kp = 2.0; ki = 0.5; kd = 0.2; ff = ff_gain * 1.5; }
    else { kp = 3.0; ki = 1.0; kd = 0.5; ff = ff_gain * 2.0; }
    double p_term = kp * pos_err;
    double d_term = kd * vel_err;
    double control = p_term + ki * (pos_err * 0.1) + d_term + ff;
    double abs_ctrl = fabs(control);
    double max_out = vel_limit * derate;
    if (abs_ctrl > max_out) control = max_out * (control > 0 ? 1.0 : -1.0);
    double abs_acc = fabs(control * 10.0);
    if (abs_acc > acc_limit * derate) control = (acc_limit * derate / 10.0) * (control > 0 ? 1.0 : -1.0);
    return control * derate;
}
#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return motion_ctrl_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif