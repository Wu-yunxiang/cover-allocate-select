#include <math.h>

double csv_field_validator_local(double val, double type_code, double min_val, double max_val, double precision, int strict_mode) {
    double status = 0.0;
    if (precision < 0.0 || precision > 10.0) return -1.0;
    if (type_code < 0.5) {
        if (val < min_val) return -2.0;
        if (val > max_val) return -3.0;
        if (strict_mode == 1 && fmod(val, 1.0) != 0.0) return -4.0;
        status = 1.0;
    } else if (type_code < 1.5) {
        double scaled = val * pow(10.0, precision);
        if (scaled < min_val * pow(10.0, precision)) return -5.0;
        if (scaled > max_val * pow(10.0, precision)) return -6.0;
        status = 2.0;
    } else if (type_code < 2.5) {
        if (val == 0.0) return -7.0;
        if (val < 0.0 && strict_mode == 1) return -8.0;
        if (fabs(val) > 1e6) status = 3.0;
        else status = 4.0;
    } else {
        if (strict_mode == 2) {
            if (val < min_val || val > max_val) return -9.0;
            status = 5.0;
        } else {
            status = 6.0;
        }
    }
    if (precision > 5.0 && strict_mode == 1) status += 10.0;
    return status;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return csv_field_validator_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif