#include <math.h>
#include <float.h>

#define MAXLOG 7.09782712893383996732E2
#define MACHEP 1.11022302462515654042E-16
#define SQRT2 1.41421356237309504880

static double polevl(double x, const double coef[], int N) {
    double ans; int i; const double *p;
    p = coef; ans = *p++; i = N;
    do ans = ans * x + *p++; while (--i);
    return ans;
}

static double p1evl(double x, const double coef[], int N) {
    double ans; int i; const double *p;
    p = coef; ans = x + *p++; i = N-1;
    do ans = ans * x + *p++; while (--i);
    return ans;
}

static const double P[] = {
    2.46196981473530512524e-10, 5.64189564831068821977e-1,
    7.46321056442269912687e0, 4.86371970985681366614e1,
    1.96520832956077098242e2, 5.26445194995477358631e2,
    9.34528527171957607540e2, 1.02755188689515710272e3,
    5.57535335369399327526e2
};
static const double Q[] = {
    1.0, 1.32281951154150519217e1, 8.67072140885989742329e1,
    3.54937778887819891062e2, 9.75708501743205489753e2,
    1.82390916687909736289e3, 2.24633760818710981792e3,
    1.65666309194161350182e3, 5.57535335369399327526e2
};
static const double R[] = {
    2.46196981473530512524e-10, 5.64189564831068821977e-1,
    7.46321056442269912687e0, 4.86371970985681366614e1,
    1.96520832956077098242e2, 5.26445194995477358631e2,
    9.34528527171957607540e2, 1.02755188689515710272e3
};
static const double S[] = {
    1.0, 1.32281951154150519217e1, 8.67072140885989742329e1,
    3.54937778887819891062e2, 9.75708501743205489753e2,
    1.82390916687909736289e3, 2.24633760818710981792e3,
    1.65666309194161350182e3
};
static const double T[] = {
    1.0, 1.68862163730397266619e-1, 2.20093865182400663600e-2,
    1.65967853471385225624e-3, 8.46185671713929134304e-5,
    3.08736572165023623600e-6, 7.50684300812419712000e-8,
    1.05640313430449631500e-9
};
static const double U[] = {
    1.0, 1.78862163730397266619e-1, 2.30093865182400663600e-2,
    1.75967853471385225624e-3, 8.96185671713929134304e-5,
    3.18736572165023623600e-6, 7.80684300812419712000e-8,
    1.15640313430449631500e-9
};

static double erfc_local(double a) {
    double x, z, p, q, y;
    x = (a < 0.0) ? -a : a;
    if (x < 1.0) {
        double t = a * a;
        y = a * polevl(t, T, 4) / p1evl(t, U, 5);
        return 1.0 - y;
    }
    z = -a * a;
    if (z < -MAXLOG) return (a < 0) ? 2.0 : 0.0;
    z = exp(z);
    if (x < 8.0) { p = polevl(x, P, 8); q = p1evl(x, Q, 8); }
    else { p = polevl(x, R, 5); q = p1evl(x, S, 6); }
    y = z * p / q;
    return (a < 0) ? 2.0 - y : y;
}

static double erf_local(double x) {
    double y, z;
    if (fabs(x) > 1.0) return 1.0 - erfc_local(x);
    z = x * x;
    y = x * polevl(z, T, 4) / p1evl(z, U, 5);
    return y;
}

double ndtr(double a) {
    double x, y, z, p, q;
    if (a == 0.0) return 0.5;
    x = (a < 0) ? -a : a;
    if (x < 1.0) { y = 0.5 + 0.5 * erf_local(a); return y; }
    y = 0.5 * exp(-0.5 * a * a);
    if (y > 0.0) {
        if (x < 8.0) { p = polevl(x, P, 8); q = p1evl(x, Q, 8); }
        else { p = polevl(x, R, 5); q = p1evl(x, S, 6); }
        y *= p / q;
    }
    return (a < 0) ? 1.0 - y : y;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x) {
    return ndtr(x);
}
#ifdef __cplusplus
}
#endif