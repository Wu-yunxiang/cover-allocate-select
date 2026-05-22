#include <math.h>

double thermostat_ctrl_local(double room_temp, double set_temp, double outdoor_temp, double humidity, double occupancy, double time_of_day, double mode, double fan_speed, double error_code) {
    double hvac_cmd = 0.0, fan_out = 0.0, efficiency = 0.0, state = 0.0;
    if (error_code > 0.0) return -1.0;
    if (mode < 0.5) { hvac_cmd = 0.0; fan_out = 0.0; state = 1.0; }
    else if (mode < 1.5) {
        if (room_temp < set_temp - 2.0) { hvac_cmd = 1.0; fan_out = 0.8; state = 2.0; }
        else if (room_temp < set_temp - 0.5) { hvac_cmd = 0.5; fan_out = 0.5; state = 3.0; }
        else if (room_temp > set_temp + 2.0) { hvac_cmd = -1.0; fan_out = 0.9; state = 4.0; }
        else if (room_temp > set_temp + 0.5) { hvac_cmd = -0.5; fan_out = 0.4; state = 5.0; }
        else { hvac_cmd = 0.0; fan_out = 0.2; state = 6.0; }
    } else {
        double eco_factor = (outdoor_temp > 30.0) ? 0.7 : (outdoor_temp < 5.0) ? 0.6 : 0.9;
        if (occupancy < 0.5) { set_temp += 2.0; eco_factor *= 0.8; }
        if (time_of_day < 6.0 || time_of_day > 22.0) { set_temp += 1.5; }
        double diff = room_temp - set_temp;
        if (diff > 3.0) { hvac_cmd = -1.0 * eco_factor; fan_out = 1.0; state = 7.0; }
        else if (diff > 1.0) { hvac_cmd = -0.6 * eco_factor; fan_out = 0.6; state = 8.0; }
        else if (diff < -3.0) { hvac_cmd = 1.0 * eco_factor; fan_out = 1.0; state = 9.0; }
        else if (diff < -1.0) { hvac_cmd = 0.6 * eco_factor; fan_out = 0.6; state = 10.0; }
        else { hvac_cmd = 0.0; fan_out = 0.3; state = 11.0; }
    }
    if (humidity > 70.0) { fan_out = fmax(fan_out, 0.7); state += 0.5; }
    else if (humidity < 30.0) { fan_out = fmax(fan_out, 0.5); }
    if (fan_speed > 0.5) fan_out = fmin(fan_out + 0.2, 1.0);
    efficiency = fabs(hvac_cmd) * 0.5 + (1.0 - fan_out) * 0.5;
    return hvac_cmd * 100.0 + fan_out * 10.0 + state;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return thermostat_ctrl_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif