#include <math.h>

double PID_update_local(double kp, double ki, double kd, double i_max, double i_min, double out_max, double out_min, double integral, double last_error, double last_derivative, int auto_mode, double error, double dt) {
    double output, derivative;
    if (dt <= 0.0) dt = 0.01;
    if (auto_mode) {
        integral += error * dt;
        if (integral > i_max) integral = i_max;
        else if (integral < i_min) integral = i_min;
        derivative = (error - last_error) / dt;
        output = kp * error + ki * integral + kd * derivative;
        if (output > out_max) output = out_max;
        else if (output < out_min) output = out_min;
        return output;
    }
    return 0.0;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8, double x9, double x10, double x11, double x12) {
    return PID_update_local(x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, (int)x10, x11, x12);
}
#ifdef __cplusplus
}
#endif