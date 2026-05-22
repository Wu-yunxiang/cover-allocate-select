#include <math.h>
double interlock_ctrl_local(double pressure, double temp, double flow, double vibration, double door_state, double e_stop, double op_mode, double alarm_level, double time_since_reset) {
    double status = 0.0, limit = 1.0;
    if (e_stop > 0.5) return -1000.0;
    if (door_state > 0.5 && op_mode > 0.5) return -900.0;
    double p_factor = 1.0, t_factor = 1.0, f_factor = 1.0, v_factor = 1.0;
    if (pressure > 50.0) p_factor = 0.2;
    else if (pressure > 30.0) p_factor = 0.5;
    else if (pressure < 5.0) p_factor = 0.8;
    if (temp > 100.0) t_factor = 0.1;
    else if (temp > 80.0) t_factor = 0.4;
    else if (temp < 20.0) t_factor = 0.7;
    if (flow > 200.0 || flow < 10.0) f_factor = 0.3;
    else if (flow > 150.0 || flow < 30.0) f_factor = 0.6;
    if (vibration > 10.0) v_factor = 0.2;
    else if (vibration > 5.0) v_factor = 0.5;
    limit = p_factor * t_factor * f_factor * v_factor;
    if (op_mode < 0.5) status = 1.0;
    else if (op_mode < 1.5) {
        if (limit > 0.6) status = 2.0;
        else if (limit > 0.3) status = 3.0;
        else status = 4.0;
    } else {
        if (alarm_level > 2.0) status = 5.0;
        else if (alarm_level > 1.0) status = 6.0;
        else if (limit > 0.5) status = 7.0;
        else status = 8.0;
    }
    if (time_since_reset > 3600.0) limit *= 0.8;
    else if (time_since_reset > 600.0) limit *= 0.9;
    return status * 100.0 + limit * 10.0;
}
#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return interlock_ctrl_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif