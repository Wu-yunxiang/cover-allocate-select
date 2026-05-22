#include <math.h>
#define GSL_DBL_EPSILON 2.2204460492503131e-16
static double hyperg_series(double a, double b, double x) {
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 500; n++) {
        term *= (a + n - 1.0) / (b + n - 1.0) * x / n;
        sum += term;
        if (fabs(term) < GSL_DBL_EPSILON * fabs(sum)) break;
    }
    return sum;
}
static double hyperg_asym(double a, double b, double x) {
    double fac = exp(x) * pow(x, a - b) / tgamma(a);
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 200; n++) {
        term *= (b - a + n - 1.0) * (1.0 - a + n - 1.0) / (n * x);
        sum += term;
        if (fabs(term) < GSL_DBL_EPSILON * fabs(sum)) break;
    }
    return fac * sum;
}
double gsl_sf_hyperg_1F1_local(double a, double b, double x) {
    if (b <= 0.0 && b == floor(b)) return 0.0;
    if (fabs(x) < 1e-10) return 1.0;
    if (x < 0.0) return hyperg_series(a, b, x);
    if (a > 0.0 && b > 0.0 && x < 10.0) return hyperg_series(a, b, x);
    if (a > 0.0 && x > 20.0) return hyperg_asym(a, b, x);
    if (a < 0.0 && x > 0.0) {
        double r1 = hyperg_series(a, b, x);
        double r2 = exp(x) * hyperg_series(b - a, b, -x);
        return (b > 0.0) ? (r1 - r2) : r1;
    }
    return hyperg_series(a, b, x);
}
#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2) { return gsl_sf_hyperg_1F1_local(x0, x1, x2); }
#ifdef __cplusplus
}
#endif