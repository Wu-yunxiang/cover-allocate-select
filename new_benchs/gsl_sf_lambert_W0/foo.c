#include <math.h>
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

double gsl_sf_lambert_W0_local(double x) {
    double w, ew, p, q, dp;
    if (x < -1.0/M_E) return -2.0;
    if (x == 0.0) return 0.0;
    if (x < 1.0) {
        double sqrt_term = sqrt(2.0 * (M_E * x + 1.0));
        w = -1.0 + sqrt_term - sqrt_term*sqrt_term/3.0;
    } else {
        double lnx = log(x);
        if (x < 3.0) w = 0.5;
        else w = lnx - log(lnx);
    }
    for (int i = 0; i < 8; i++) {
        ew = exp(w);
        p = w * ew - x;
        q = ew * (w + 1.0);
        if (fabs(p) < 1e-15 * fabs(x)) break;
        dp = p / q;
        w -= dp;
    }
    return w;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0) { return gsl_sf_lambert_W0_local(x0); }
#ifdef __cplusplus
}
#endif