#include <math.h>
#define GSL_DBL_MIN 2.2250738585072014e-308
static double gamma_series(double a, double x) {
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 300; n++) {
        term *= x / (a + n); sum += term;
        if (fabs(term) < 1e-14 * fabs(sum)) break;
    }
    return sum / a;
}
static double gamma_contfrac(double a, double x) {
    double c = 1.0, d = 1.0 - a * x / (a + 1.0);
    if (fabs(d) < GSL_DBL_MIN) d = GSL_DBL_MIN; d = 1.0 / d; double h = d;
    for (int m = 1; m <= 300; m++) {
        double num = m * (1.0 - a) * x / ((a + 2.0*m - 1.0) * (a + 2.0*m));
        d = 1.0 + num * d; if (fabs(d) < GSL_DBL_MIN) d = GSL_DBL_MIN; d = 1.0 / d;
        c = 1.0 + num / c; if (fabs(c) < GSL_DBL_MIN) c = GSL_DBL_MIN;
        h *= d * c;
        num = -(a + m) * x / ((a + 2.0*m) * (a + 2.0*m + 1.0));
        d = 1.0 + num * d; if (fabs(d) < GSL_DBL_MIN) d = GSL_DBL_MIN; d = 1.0 / d;
        c = 1.0 + num / c; if (fabs(c) < GSL_DBL_MIN) c = GSL_DBL_MIN;
        h *= d * c;
        if (fabs(d * c - 1.0) < 1e-14) break;
    }
    return h;
}
double gsl_cdf_gamma_P_local(double x, double a, double b) {
    if (x < 0.0 || a <= 0.0 || b <= 0.0) return 0.0;
    if (x == 0.0) return 0.0;
    double ax = x / b;
    if (ax == 0.0) return 0.0;
    double log_val = a * log(ax) - ax - lgamma(a);
    if (log_val < -700.0) return (ax > a + 1.0) ? 1.0 : 0.0;
    double front = exp(log_val);
    double res = (ax < a + 1.0) ? front * gamma_series(a, ax) : 1.0 - front * gamma_contfrac(a, ax);
    return (res > 1.0) ? 1.0 : ((res < 0.0) ? 0.0 : res);
}
#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2) { return gsl_cdf_gamma_P_local(x0, x1, x2); }
#ifdef __cplusplus
}
#endif