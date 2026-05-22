#include <math.h>

double protocol_parser_local(double byte1, double byte2, double length, double checksum, double flags, double mode) {
    double status = 0.0;
    if (byte1 < 0.0 || byte1 > 255.0) return -1.0;
    if (byte2 < 0.0 || byte2 > 255.0) return -1.0;
    if (mode < 0.5) {
        if (length < 4.0 || length > 128.0) return -2.0;
        if (flags > 1.0) return -3.0;
    } else if (mode < 1.5) {
        if (length < 8.0 || length > 512.0) return -2.0;
        if (flags > 3.0) return -3.0;
    } else {
        if (length < 2.0 || length > 64.0) return -2.0;
    }
    double expected = fmod((byte1 + byte2 + length) * 1.1, 256.0);
    if (fabs(checksum - expected) > 0.5) return -4.0;
    if (flags > 0.0) {
        if (flags < 1.0) status = 1.0;
        else if (flags < 2.0) status = 2.0;
        else status = 3.0;
    } else {
        status = 0.0;
    }
    if (length > 256.0 && mode < 1.5) status += 10.0;
    return status;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return protocol_parser_local(x0, x1, x2, x3, x4, x5);
}
#ifdef __cplusplus
}
#endif