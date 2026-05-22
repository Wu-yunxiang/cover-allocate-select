#include <math.h>

double obstacle_avoidance_nav_local(double target_x, double target_y, double obs_x, double obs_y, double robot_v, double max_v, double safe_dist, int mode) {
    double dx = target_x, dy = target_y;
    double dist_to_target = sqrt(dx*dx + dy*dy);
    if (dist_to_target < 0.1) return 0.0;
    double obs_dx = obs_x, obs_dy = obs_y;
    double dist_to_obs = sqrt(obs_dx*obs_dx + obs_dy*obs_dy);
    double desired_angle = atan2(dy, dx);
    double obs_angle = atan2(obs_dy, obs_dx);
    double diff_angle = desired_angle - obs_angle;
    if (diff_angle > 3.14159) diff_angle -= 6.28318;
    if (diff_angle < -3.14159) diff_angle += 6.28318;
    double repulsion = 0.0;
    if (dist_to_obs < safe_dist * 2.0) {
        if (dist_to_obs < safe_dist) repulsion = 1.0;
        else repulsion = (safe_dist * 2.0 - dist_to_obs) / safe_dist;
    }
    double steering = desired_angle;
    if (mode == 0) {
        if (repulsion > 0.5) {
            if (diff_angle > 0.0) steering -= 1.5 * repulsion;
            else steering += 1.5 * repulsion;
        }
    } else if (mode == 1) {
        if (repulsion > 0.2) {
            if (fabs(diff_angle) < 0.5) steering = obs_angle + 1.57;
            else steering = desired_angle;
        }
    } else {
        steering = desired_angle * (1.0 - repulsion) + obs_angle * repulsion;
    }
    double speed = robot_v * (dist_to_target / 10.0);
    if (speed > max_v) speed = max_v;
    if (repulsion > 0.8) speed *= 0.3;
    return steering * speed;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7) {
    return obstacle_avoidance_nav_local(x0, x1, x2, x3, x4, x5, x6, (int)x7);
}
#ifdef __cplusplus
}
#endif