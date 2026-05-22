//https://raw.githubusercontent.com/ampl/gsl/master/cdf/tdist.c

#include <math.h>
static double log1p_local(double x) { double y = 1.0 + x; return y == 1.0 ? x : x * log(y) / (y - 1.0); }
static double beta_inc_local(double a, double b, double x) {
    double bt, apb, t, ax, sum, term; int n;
    if (x < 0.0 || x > 1.0) return 0.0;
    if (x == 0.0 || x == 1.0) return (x == 0.0) ? 0.0 : 1.0;
    bt = exp(a * log(x) + b * log1p_local(-x) - log(a) - log1p_local(-b));
    if (x < (a + 1.0) / (a + b + 2.0)) {
        t = x; apb = a + b; sum = 1.0; term = 1.0;
        for (n = 0; n < 200; n++) {
            term *= (a + n) * (apb + n) * t / ((a + n + 1.0) * (a + n + 1.0));
            sum += term;
            if (fabs(term) < 1e-12 * fabs(sum)) break;
        }
        return bt * sum / a;
    } else {
        t = 1.0 - x; apb = a + b; sum = 1.0; term = 1.0;
        for (n = 0; n < 200; n++) {
            term *= (b + n) * (apb + n) * t / ((b + n + 1.0) * (b + n + 1.0));
            sum += term;
            if (fabs(term) < 1e-12 * fabs(sum)) break;
        }
        return 1.0 - bt * sum / b;
    }
}
double gsl_tdist_P_local(double x, double nu) {
    double ax, p, t;
    if (nu <= 0.0) return 0.0;
    ax = fabs(x);
    t = nu / (nu + x * x);
    p = 0.5 * beta_inc_local(nu * 0.5, 0.5, t);
    if (x < 0.0) return p;
    return 1.0 - p;
}
#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1) { return gsl_tdist_P_local(x0, x1); }
#ifdef __cplusplus
}
#endif