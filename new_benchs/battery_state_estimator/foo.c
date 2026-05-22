#include <math.h>

double battery_state_estimator_local(double voltage, double current, double temp, double soc, double time_delta, int mode) {
    double new_soc = soc;
    double status_code = 0.0;
    if (temp < -20.0) { status_code = -3.0; return status_code; }
    if (temp > 60.0) { status_code = -4.0; return status_code; }
    if (mode == 0) {
        if (current > 0.0) new_soc += (current * time_delta) / 3600.0;
        else new_soc -= (fabs(current) * time_delta * 1.1) / 3600.0;
    } else if (mode == 1) {
        double temp_factor = 1.0 - (fabs(temp - 25.0) * 0.005);
        if (temp_factor < 0.5) temp_factor = 0.5;
        if (current > 0.0) new_soc += (current * time_delta * temp_factor) / 3600.0;
        else new_soc -= (fabs(current) * time_delta * 1.1 * temp_factor) / 3600.0;
    }
    if (new_soc > 100.0) new_soc = 100.0;
    else if (new_soc < 0.0) new_soc = 0.0;
    if (voltage > 4.2) status_code = 1.0;
    else if (voltage > 3.7) status_code = 0.0;
    else if (voltage > 3.2) status_code = -1.0;
    else if (voltage > 2.8) status_code = -2.0;
    else status_code = -3.0;
    if (current > 10.0 && voltage < 3.5) status_code -= 1.0;
    return new_soc + status_code * 0.1;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return battery_state_estimator_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif