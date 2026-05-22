#include <math.h>
#include <float.h>

static double beta_inc_series(double a, double b, double x) {
    double sum = 1.0, term = 1.0, ap = a + b;
    for (int n = 0; n < 300; n++) {
        double num = (a + n) * (ap + n) * x;
        double den = (a + n + 1.0) * (a + n + 1.0);
        term *= num / den;
        sum += term;
        if (fabs(term) < DBL_EPSILON * fabs(sum)) break;
    }
    return sum / a;
}

static double beta_inc_contfrac(double a, double b, double x) {
    double ap = a + b, c = 1.0, d = 1.0 - ap * x / (a + 1.0);
    if (fabs(d) < 1e-30) d = 1e-30;
    d = 1.0 / d; double h = d;
    for (int m = 1; m <= 300; m++) {
        double num = m * (b - m) * x / ((a + 2.0*m - 1.0) * (a + 2.0*m));
        d = 1.0 + num * d; if (fabs(d) < 1e-30) d = 1e-30; d = 1.0 / d;
        c = 1.0 + num / c; if (fabs(c) < 1e-30) c = 1e-30;
        h *= d * c; num = -(a + m) * (a + b + m) * x / ((a + 2.0*m) * (a + 2.0*m + 1.0));
        d = 1.0 + num * d; if (fabs(d) < 1e-30) d = 1e-30; d = 1.0 / d;
        c = 1.0 + num / c; if (fabs(c) < 1e-30) c = 1e-30;
        h *= d * c;
        if (fabs(d * c - 1.0) < DBL_EPSILON) break;
    }
    return h;
}

double gsl_cdf_beta_P_local(double x, double a, double b) {
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;
    if (a <= 0.0 || b <= 0.0) return 0.0;
    double logfront = a * log(x) + b * log1p(-x) - log(a) - lgamma(a) - lgamma(b) + lgamma(a + b);
    if (logfront < -700.0) return (x < 0.5) ? 0.0 : 1.0;
    double front = exp(logfront);
    double res;
    if (x < (a + 1.0) / (a + b + 2.0)) {
        res = front * beta_inc_series(a, b, x);
    } else {
        res = 1.0 - front * beta_inc_contfrac(b, a, 1.0 - x);
    }
    if (res > 1.0) return 1.0;
    if (res < 0.0) return 0.0;
    return res;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2) { return gsl_cdf_beta_P_local(x0, x1, x2); }
#ifdef __cplusplus
}
#endif