#include <math.h>

double sensor_fusion_local(double gyro, double accel, double alpha, double dt, double gyro_thresh, double accel_thresh, int sync) {
    double angle = 0.0;
    double bias = 0.0;
    if (dt <= 0.0) dt = 0.01;
    if (sync == 0) return accel;
    double gyro_rate = gyro - bias;
    if (fabs(gyro_rate) > gyro_thresh) {
        bias += (gyro_rate > 0 ? 0.1 : -0.1) * dt;
    }
    double accel_angle = atan2(accel, 1.0);
    double gyro_angle = angle + gyro_rate * dt;
    if (sync == 1) {
        if (fabs(accel_angle) > accel_thresh) {
            angle = gyro_angle * 0.95 + accel_angle * 0.05;
        } else {
            angle = gyro_angle;
        }
    } else if (sync == 2) {
        angle = gyro_angle * alpha + accel_angle * (1.0 - alpha);
    } else {
        angle = accel_angle;
    }
    return fmod(angle, 6.28318530718);
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6) {
    return sensor_fusion_local(x0, x1, x2, x3, x4, x5, (int)x6);
}
#ifdef __cplusplus
}
#endif