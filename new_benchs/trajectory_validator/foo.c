#include <math.h>

double trajectory_validator_local(double pos, double vel, double acc, double max_v, double max_a, double max_j, double target) {
    double error = target - pos;
    if (fabs(error) < 0.001) return 0.0;
    double req_a = 0.0;
    double dist = fabs(error);
    double stop_dist = (vel * vel) / (2.0 * max_a);
    if (dist <= stop_dist) {
        req_a = -max_a * (error > 0 ? 1 : -1);
    } else {
        if (vel < 0 && error > 0) req_a = max_a;
        else if (vel > 0 && error < 0) req_a = -max_a;
        else req_a = (error > 0) ? max_a * 0.5 : -max_a * 0.5;
    }
    if (fabs(req_a) > max_a) req_a = max_a * (req_a > 0 ? 1 : -1);
    double new_vel = vel + req_a * 0.01;
    if (fabs(new_vel) > max_v) new_vel = max_v * (new_vel > 0 ? 1 : -1);
    double jerk = (req_a - acc) / 0.01;
    if (fabs(jerk) > max_j) {
        req_a = acc + max_j * 0.01 * (req_a > acc ? 1 : -1);
    }
    return req_a;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6) {
    return trajectory_validator_local(x0, x1, x2, x3, x4, x5, x6);
}
#ifdef __cplusplus
}
#endif