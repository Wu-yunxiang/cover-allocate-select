#include <math.h>
#include <float.h>
#include <stdint.h>

#define PI 3.1415926535897932384626433832795028841971693993751
#define SQRT2PI 2.50662827463100050241576528481104525300698674067

static int fpclassify_double(double x) {
    union { double f; uint64_t i; } u = {x};
    uint64_t e = (u.i >> 52) & 0x7ff;
    if (e == 0) return (u.i << 1) ? 3 : 2;
    if (e == 0x7ff) return (u.i << 12) ? 0 : 1;
    return 4;
}

static double __polevl(double x, const double *coef, int n) {
    double ans = 0;
    while (n-- >= 0) ans = ans * x + *coef++;
    return ans;
}

static const double S[8] = {
    8.33333333333333333333E-2, -2.77777777777777777778E-3,
    7.93650793650793650794E-4, -5.95238095238095238095E-4,
    8.41750841750841750842E-4, -1.91752691752691752692E-3,
    6.41025641025641025641E-3, -2.95506535947712418301E-2
};

static double lgamma_r_local(double x, int *signgamp) {
    double y, z, w;
    int sign = 1;
    if (fpclassify_double(x) == 0) return x*x;
    if (fpclassify_double(x) == 1) return INFINITY;
    if (x == 0) return INFINITY;
    if (x < 0) {
        if (floor(x) == x) return INFINITY;
        sign = (floor(x) == 2*floor(x/2)) ? -1 : 1;
        x = -x;
    }
    if (x < 2) {
        if (x < 1e-308) { *signgamp = sign; return -log(x); }
        int n; y = lgamma_r_local(x+1, &n);
        *signgamp = sign; return y - log(x);
    }
    if (x > 1e17) { *signgamp = sign; return x*(log(x)-1); }
    y = log(x); z = 1/(x*x); w = __polevl(z, S, 7) / x;
    y = (x-0.5)*y - x + 0.5*log(2*PI) + w;
    *signgamp = sign; return y;
}

double tgamma(double x) {
    double y, z, w, r;
    int sign;
    if (fpclassify_double(x) == 0) return x;
    if (fpclassify_double(x) == 1) return (x > 0) ? INFINITY : NAN;
    if (x == 0) return (signbit(x) ? -INFINITY : INFINITY);
    if (x < 0 && floor(x) == x) return NAN;
    if (x < -1e-17) {
        y = lgamma_r_local(-x, &sign);
        z = sin(PI * x);
        if (z == 0) return (sign > 0) ? INFINITY : -INFINITY;
        r = -PI / (z * exp(y));
        return (sign > 0) ? r : -r;
    }
    if (x < 2) return lgamma_r_local(x+1, &sign) - log(x);
    if (x > 1e17) return INFINITY;
    y = log(x); z = 1/(x*x); w = __polevl(z, S, 7) / x;
    r = (x-0.5)*y - x + 0.5*log(2*PI) + w;
    return exp(r);
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x) {
    return tgamma(x);
}
#ifdef __cplusplus
}
#endif