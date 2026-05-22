#include <math.h>
#include <float.h>

#ifndef M_EULER
#define M_EULER 0.57721566490153286060
#endif

double gsl_sf_exp_int_E1_local(double x) {
    double res, term, sum;
    if (x < 0.0) return -1.0;
    if (x == 0.0) return 1.0/0.0;
    if (x < 1.0) {
        double x2 = x*x;
        sum = 1.0 - x + x2/4.0 - x2*x/18.0 + x2*x2/96.0;
        res = -M_EULER - log(x) + x * sum;
    } else if (x < 10.0) {
        sum = 0.0; term = 1.0;
        for (int n = 0; n < 50; n++) {
            term *= -x / (n + 1);
            sum += term / (n + 1);
            if (fabs(term) < DBL_EPSILON * fabs(sum)) break;
        }
        res = exp(-x) * (-log(x) + sum);
    } else {
        double invx = 1.0 / x;
        sum = 1.0 - invx + 2.0*invx*invx - 6.0*invx*invx*invx;
        res = exp(-x) * sum * invx;
    }
    if (res < 0.0 && fabs(res) < 1e-15) return 0.0;
    return res;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0) { return gsl_sf_exp_int_E1_local(x0); }
#ifdef __cplusplus
}
#endif