#include <math.h>

double robot_interp_local(double target_pos, double curr_pos, double max_vel, double max_acc, double limit_min, double limit_max, double sing_score, double path_mode, double collision_risk) {
    double cmd_vel = 0.0, cmd_acc = 0.0, state = 0.0;
    if (collision_risk > 0.8) return -200.0;
    if (target_pos < limit_min || target_pos > limit_max) return -150.0;
    double error = target_pos - curr_pos;
    if (fabs(error) < 0.01) return 0.0;
    if (path_mode < 0.5) {
        cmd_vel = max_vel * 0.5 * (error > 0.0 ? 1.0 : -1.0);
        state = 1.0;
    } else if (path_mode < 1.5) {
        double dist = fabs(error);
        double brake_dist = (max_vel * max_vel) / (2.0 * max_acc);
        if (dist < brake_dist) cmd_vel = -max_acc * 0.5 * (error > 0.0 ? 1.0 : -1.0);
        else cmd_vel = max_vel * (error > 0.0 ? 1.0 : -1.0);
        state = 2.0;
    } else {
        double sing_factor = 1.0 - (sing_score > 0.7 ? 0.5 : (sing_score > 0.4 ? 0.2 : 0.0));
        double safe_vel = max_vel * sing_factor;
        if (collision_risk > 0.5) safe_vel *= 0.4;
        else if (collision_risk > 0.2) safe_vel *= 0.7;
        cmd_vel = safe_vel * (error > 0.0 ? 1.0 : -1.0);
        state = 3.0;
    }
    if (fabs(cmd_vel) > max_vel) cmd_vel = max_vel * (cmd_vel > 0.0 ? 1.0 : -1.0);
    if (curr_pos + cmd_vel < limit_min) cmd_vel = limit_min - curr_pos;
    else if (curr_pos + cmd_vel > limit_max) cmd_vel = limit_max - curr_pos;
    return cmd_vel * 100.0 + state;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return robot_interp_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif