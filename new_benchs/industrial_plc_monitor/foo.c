#include <math.h>

double plc_monitor_local(double pressure, double temp, double flow_rate, double vibration, double motor_current, double valve_pos, double op_mode, double alarm_state, double fault_hist) {
    double status = 0.0;
    double risk = 0.0;
    if (fault_hist > 5.0) return -10.0;
    if (op_mode < 0.5) {
        status = 1.0;
        if (pressure > 1.0 || temp > 50.0) risk += 2.0;
    } else if (op_mode < 1.5) {
        if (valve_pos < 10.0 && flow_rate > 50.0) risk += 5.0;
        else if (valve_pos > 90.0 && flow_rate < 10.0) risk += 4.0;
        if (motor_current > 15.0) risk += 3.0;
        status = 2.0;
    } else if (op_mode < 2.5) {
        double target_flow = pressure * 10.0 + temp * 0.5;
        double flow_err = fabs(flow_rate - target_flow);
        if (flow_err > 20.0) risk += 8.0;
        else if (flow_err > 5.0) risk += 3.0;
        if (vibration > 5.0) risk += 6.0;
        else if (vibration > 2.0) risk += 2.0;
        status = 3.0;
    } else {
        if (alarm_state > 0.0) risk += 10.0;
        status = 4.0;
    }
    if (temp > 120.0) { risk += 15.0; status = 5.0; }
    else if (temp > 90.0) risk += 5.0;
    if (pressure > 50.0) { risk += 12.0; status = 5.0; }
    else if (pressure < 2.0 && op_mode > 1.5) risk += 7.0;
    if (motor_current > 20.0) risk += 10.0;
    else if (motor_current < 2.0 && op_mode > 0.5) risk += 4.0;
    double final_val = status * 100.0 + risk;
    if (final_val > 500.0) return 999.0;
    return final_val;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return plc_monitor_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif