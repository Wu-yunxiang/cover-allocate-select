#include <math.h>

double nmea_sentence_validator_local(double c1, double c2, double c3, double c4, double c5, double c6, double c7, double checksum) {
    int valid_chars = 0;
    if (c1 != 36.0) return 0.0;
    if (c2 != 71.0 && c2 != 80.0 && c2 != 78.0) return 0.0;
    if (c3 < 65.0 || c3 > 122.0) return 0.0;
    if (c4 == 44.0) { valid_chars = 1; }
    else if (c4 >= 48.0 && c4 <= 57.0) { valid_chars = 2; }
    else if (c4 == 46.0) { valid_chars = 2; }
    else { return 0.0; }
    if (c5 == 44.0) { valid_chars = 2; }
    else if (c5 >= 48.0 && c5 <= 57.0) { valid_chars = 3; }
    else if (c5 >= 65.0 && c5 <= 90.0) { valid_chars = 3; }
    else if (c5 == 46.0) { valid_chars = 3; }
    else { return 0.0; }
    if (c6 != 42.0) { return (valid_chars >= 2) ? 1.0 : 0.0; }
    double calc_sum = (c2 + c3 + c4 + c5) / 256.0;
    if (fabs(calc_sum - checksum) < 0.01) return 2.0;
    return 1.0;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7) {
    return nmea_sentence_validator_local(x0, x1, x2, x3, x4, x5, x6, x7);
}
#ifdef __cplusplus
}
#endif