#include <math.h>

double log_filter_local(double severity, double module_id, double timestamp, double err_code, double user_lvl, double filter_mode) {
    double pass = 0.0;
    if (severity < 0.0 || severity > 10.0) return 0.0;
    if (module_id < 1.0 || module_id > 100.0) return 0.0;
    if (filter_mode < 0.5) {
        if (severity >= 5.0) pass = 1.0;
        else if (severity >= 3.0) pass = 0.5;
        else pass = 0.0;
    } else if (filter_mode < 1.5) {
        if (module_id < 10.0) pass = (severity >= 2.0) ? 1.0 : 0.0;
        else if (module_id < 50.0) pass = (severity >= 4.0) ? 1.0 : 0.0;
        else pass = (severity >= 7.0) ? 1.0 : 0.0;
    } else {
        if (err_code > 0.0) {
            if (err_code < 100.0) pass = 1.0;
            else if (err_code < 500.0) pass = (severity >= 6.0) ? 1.0 : 0.0;
            else pass = 0.0;
        } else {
            if (user_lvl > 0.8) pass = 1.0;
            else if (user_lvl > 0.5) pass = (severity >= 3.0) ? 1.0 : 0.0;
            else pass = (severity >= 8.0) ? 1.0 : 0.0;
        }
    }
    if (timestamp > 1000000.0) pass *= 0.9;
    return pass;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return log_filter_local(x0, x1, x2, x3, x4, x5);
}
#ifdef __cplusplus
}
#endif