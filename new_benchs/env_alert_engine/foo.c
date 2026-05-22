#include <math.h>

double env_alert_engine_local(double temp, double humidity, double wind, double pressure, double zone, int severity) {
    double alert_level = 0.0;
    if (zone < 1.0 || zone > 5.0) return -1.0;
    double base_risk = 0.0;
    if (temp > 40.0) base_risk += 3.0;
    else if (temp > 30.0) base_risk += 1.0;
    if (humidity > 80.0) base_risk += 2.0;
    else if (humidity > 60.0) base_risk += 0.5;
    if (wind > 50.0) base_risk += 4.0;
    else if (wind > 30.0) base_risk += 1.5;
    if (pressure < 980.0) base_risk += 2.5;
    if (severity == 1) alert_level = base_risk * 1.0;
    else if (severity == 2) alert_level = base_risk * 1.5;
    else alert_level = base_risk * 2.0;
    if (zone > 3.0) alert_level *= 1.2;
    if (temp < -20.0) alert_level += 3.0;
    if (alert_level > 10.0) return 10.0;
    if (alert_level < 0.0) return 0.0;
    return alert_level;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return env_alert_engine_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif