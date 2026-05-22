#include <math.h>

double nav_planner_local(double dist_goal, double angle_goal, double dist_obs, double angle_obs, double vel, double battery, double terrain_slope, double mode, double fault_code) {
    double cmd_speed = 0.0, cmd_angle = 0.0;
    if (fault_code > 0.0) return -100.0;
    if (battery < 10.0) return -50.0;
    if (mode < 0.5) {
        if (dist_goal < 0.5) return 0.0;
        cmd_speed = 2.0; cmd_angle = angle_goal;
    } else if (mode < 1.5) {
        if (dist_obs < 2.0 && fabs(angle_goal - angle_obs) < 0.5) {
            if (dist_obs < 1.0) { cmd_speed = 0.0; cmd_angle = angle_obs + 1.57; }
            else if (dist_obs < 1.5) { cmd_speed = 0.5; cmd_angle = angle_obs + 0.78; }
            else { cmd_speed = 1.0; cmd_angle = angle_goal; }
        } else {
            cmd_speed = 1.5; cmd_angle = angle_goal;
        }
    } else {
        double slope_comp = terrain_slope * 0.2;
        if (terrain_slope > 15.0) { cmd_speed = 0.3; }
        else if (terrain_slope > 5.0) { cmd_speed = 0.8 - slope_comp; }
        else if (terrain_slope < -5.0) { cmd_speed = 1.5 + slope_comp; }
        else { cmd_speed = 1.2; }
        if (dist_obs < 3.0) {
            if (angle_obs > 0.0) cmd_angle = angle_goal - 0.5;
            else cmd_angle = angle_goal + 0.5;
        } else {
            cmd_angle = angle_goal;
        }
    }
    if (battery < 30.0) cmd_speed *= 0.6;
    else if (battery < 60.0) cmd_speed *= 0.85;
    if (dist_goal < 1.0) cmd_speed *= 0.3;
    else if (dist_goal < 5.0) cmd_speed *= 0.7;
    cmd_speed = fmax(0.0, fmin(cmd_speed, 3.0));
    return cmd_speed * 100.0 + cmd_angle * 10.0;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return nav_planner_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif