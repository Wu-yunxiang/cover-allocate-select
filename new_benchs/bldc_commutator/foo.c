#include <math.h>

double bldc_commutator_local(double hall_a, double hall_b, double hall_c, double pwm_duty, double comm_angle, int dir) {
    double phase_u = 0.0, phase_v = 0.0, phase_w = 0.0;
    int state = 0;
    if (hall_a > 0.5) state += 4;
    if (hall_b > 0.5) state += 2;
    if (hall_c > 0.5) state += 1;
    if (dir == 0) {
        if (state == 5) { phase_u = pwm_duty; phase_v = -pwm_duty; }
        else if (state == 1) { phase_u = pwm_duty; phase_w = -pwm_duty; }
        else if (state == 3) { phase_v = pwm_duty; phase_w = -pwm_duty; }
        else if (state == 2) { phase_u = -pwm_duty; phase_v = pwm_duty; }
        else if (state == 6) { phase_u = -pwm_duty; phase_w = pwm_duty; }
        else if (state == 4) { phase_v = -pwm_duty; phase_w = pwm_duty; }
        else { return 0.0; }
    } else {
        if (state == 5) { phase_u = -pwm_duty; phase_v = pwm_duty; }
        else if (state == 4) { phase_u = -pwm_duty; phase_w = pwm_duty; }
        else if (state == 6) { phase_v = -pwm_duty; phase_w = pwm_duty; }
        else if (state == 2) { phase_u = pwm_duty; phase_v = -pwm_duty; }
        else if (state == 3) { phase_u = pwm_duty; phase_w = -pwm_duty; }
        else if (state == 1) { phase_v = pwm_duty; phase_w = -pwm_duty; }
        else { return 0.0; }
    }
    double adv = comm_angle * 0.1;
    return phase_u * cos(adv) + phase_v * cos(adv - 2.094) + phase_w * cos(adv - 4.189);
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return bldc_commutator_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif