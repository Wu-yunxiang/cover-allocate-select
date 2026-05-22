#include <math.h>

double path_evaluator_local(double dist_goal, double obs_density, double terrain_cost, double battery, double time_pen, double mode) {
    double cost = dist_goal;
    if (battery < 0.0 || battery > 100.0) return -1.0;
    if (dist_goal < 0.0) return -1.0;
    if (mode < 1.5) {
        cost = dist_goal * 1.0 + obs_density * 5.0 + terrain_cost;
        if (battery < 20.0) cost *= 2.0;
        else if (battery < 50.0) cost *= 1.5;
    } else if (mode < 2.5) {
        cost = sqrt(dist_goal) * 2.0 + obs_density * 10.0;
        if (terrain_cost > 5.0) cost += terrain_cost * 0.5;
        if (time_pen > 0.0) cost += time_pen * 0.1;
        if (battery < 30.0) cost *= 1.8;
    } else {
        cost = dist_goal * 0.5 + obs_density * 2.0 + terrain_cost * 0.2;
        if (battery < 10.0) cost *= 3.0;
        else if (battery < 40.0) cost *= 2.0;
        if (time_pen > 10.0) cost += time_pen * 0.05;
    }
    if (cost < 0.0) cost = 0.0;
    return cost;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return path_evaluator_local(x0, x1, x2, x3, x4, x5);
}
#ifdef __cplusplus
}
#endif