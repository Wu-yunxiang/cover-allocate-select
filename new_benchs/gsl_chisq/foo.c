#include <math.h>
static double log1p_local(double x) { double y = 1.0 + x; return y == 1.0 ? x : x * log(y) / (y - 1.0); }
static double gamma_inc_local(double a, double x) {
    double gln = 0.5 * log(2.0 * 3.141592653589793) + (a - 0.5) * log(a) - a + log1p_local(1.0 / (12.0 * a));
    double ap = a, sum = 1.0 / a, del = sum;
    for (int n = 0; n < 200; n++) {
        del *= (x * (a - n)) / ((a + 1.0 + n) * (n + 1.0));
        sum += del;
        if (fabs(del) < 1e-12 * fabs(sum)) break;
    }
    return exp(a * log(x) - x - gln) * sum;
}
double gsl_chisq_P_local(double x, double nu) {
    if (x < 0.0 || nu <= 0.0) return 0.0;
    if (x == 0.0) return 0.0;
    return gamma_inc_local(nu * 0.5, x * 0.5);
}
#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1) { return gsl_chisq_P_local(x0, x1); }
#ifdef __cplusplus
}
#endif