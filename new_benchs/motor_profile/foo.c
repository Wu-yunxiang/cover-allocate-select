#include <math.h>

double motor_profile_local(double target, double current, double max_spd, double max_acc, double max_dec, double jerk_lim, double profile) {
    double error = target - current;
    double cmd = 0.0;
    if (max_spd <= 0.0 || max_acc <= 0.0) return 0.0;
    if (fabs(error) < 0.001) return 0.0;
    double dir = (error > 0.0) ? 1.0 : -1.0;
    if (profile < 1.5) {
        cmd = max_acc * dir;
        double dist = fabs(error);
        double stop_dist = (max_spd * max_spd) / (2.0 * max_dec);
        if (dist < stop_dist) cmd = -max_dec * dir;
    } else if (profile < 2.5) {
        double t_acc = max_spd / max_acc;
        double t_dec = max_spd / max_dec;
        if (t_acc + t_dec > 1.0) cmd = max_acc * 0.5 * dir;
        else cmd = max_acc * dir;
        if (jerk_lim > 0.0 && fabs(cmd) > jerk_lim) cmd = jerk_lim * dir;
    } else {
        if (jerk_lim > 0.0) {
            cmd = (fabs(error) > 1.0) ? jerk_lim * dir : (error / 1.0) * jerk_lim * dir;
            if (cmd > max_acc) cmd = max_acc * dir;
        } else {
            cmd = max_acc * dir;
        }
    }
    if (fabs(cmd) > max_acc) cmd = max_acc * dir;
    return cmd;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6) {
    return motor_profile_local(x0, x1, x2, x3, x4, x5, x6);
}
#ifdef __cplusplus
}
#endif