#include <math.h>

double traffic_light_ctrl_local(double state, double sensor_n, double sensor_e, double emergency, double timer, int mode) {
    double next_state = state;
    if (emergency > 0.5) return 5.0;
    if (mode == 0) {
        if (state < 1.5) {
            if (sensor_n > 0.0 && timer > 10.0) next_state = 2.0;
            else if (timer > 30.0) next_state = 2.0;
        } else if (state < 3.5) {
            if (sensor_e > 0.0 && timer > 10.0) next_state = 4.0;
            else if (timer > 30.0) next_state = 4.0;
        } else if (state < 5.5) {
            next_state = 1.0;
        } else {
            next_state = 0.0;
        }
    } else if (mode == 1) {
        if (state < 1.5) {
            if (sensor_n > 0.5) next_state = 2.0;
        } else if (state < 3.5) {
            if (sensor_e > 0.5) next_state = 4.0;
        } else {
            next_state = 1.0;
        }
    } else {
        if (timer > 5.0) next_state = (state + 1.0);
        if (next_state > 5.0) next_state = 0.0;
    }
    if (sensor_n < 0.0 || sensor_e < 0.0) return -1.0;
    return next_state;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return traffic_light_ctrl_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif