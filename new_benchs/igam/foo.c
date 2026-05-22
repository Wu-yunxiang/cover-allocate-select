#include <math.h>
#include <float.h>

#define MAXLOG 7.09782712893383996732E2
#define MAXLGM 2.556348e305
#define MACHEP 1.11022302462515654042E-16
#define PI 3.14159265358979323846
#define LOG2E 1.44269504088896340736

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

static const double A[] = {
    8.33333333333333333333E-2, -2.77777777777777777778E-3,
    7.93650793650793650794E-4, -5.95238095238095238095E-4,
    8.41750841750841750842E-4, -1.91752691752691752692E-3,
    6.41025641025641025641E-3, -2.95506535947712418301E-2
};

static double igamc_local(double a, double x) {
    double ans, ax, c, yc, r, t, y, z;
    double pk, pkm1, pkm2, qk, qkm1, qkm2;
    int i;
    
    if (x <= 0.0 || a <= 0.0) return 1.0;
    if (x < 1.0 || x < a) {
        t = a * log(x) - x - lgamma(a);
        if (t < -MAXLOG) return 1.0;
        t = exp(t);
        r = a; c = 1.0; ans = 1.0;
        do {
            r += 1.0; c = c * x / r; ans += c;
        } while (c / ans > MACHEP);
        return 1.0 - ans * t / a;
    }
    
    y = a - x; z = a + x + 1.0;
    pkm2 = 1.0; qkm2 = x; pkm1 = x + 1.0; qkm1 = z * x;
    ans = pkm1 / qkm1;
    
    for (i = 0; i < 200; i++) {
        c = (i & 1) ? (a + (i+1)/2) * x : -(a + i/2) * x;
        ax = pkm2 * c + pkm1 * z;
        yc = qkm2 * c + qkm1 * z;
        pk = pkm1 * c + pkm2 * ax;
        qk = qkm1 * c + qkm2 * yc;
        if (qk != 0) {
            r = pk / qk; t = fabs((ans - r) / r);
            ans = r;
            if (t < MACHEP) break;
        }
        pkm2 = pkm1; pkm1 = pk; qkm2 = qkm1; qkm1 = qk;
        if (fabs(pk) > MAXLOG) {
            pkm2 *= MACHEP; pkm1 *= MACHEP; qkm2 *= MACHEP; qkm1 *= MACHEP;
        }
    }
    t = a * log(x) - x - lgamma(a);
    if (t < -MAXLOG) return ans;
    return ans * exp(t);
}

double igam(double a, double x) {
    double ans, ax, c, yc, r, t, y, z;
    double pk, pkm1, pkm2, qk, qkm1, qkm2;
    int i;
    
    if (x <= 0.0 || a <= 0.0) return 0.0;
    if (x > 1.0 && x > a) return 1.0 - igamc_local(a, x);
    
    ax = a * log(x) - x - lgamma(a);
    if (ax < -MAXLOG) return 0.0;
    
    ax = exp(ax);
    y = 1.0 - a; z = x + y + 1.0; c = 0.0;
    pkm2 = 1.0; qkm2 = x; pkm1 = x + 1.0; qkm1 = z * x;
    ans = pkm1 / qkm1;
    
    for (i = 0; i < 200; i++) {
        c = (i & 1) ? -(a + (i+1)/2) * x : (a + i/2) * x;
        ax = pkm2 * c + pkm1 * z;
        yc = qkm2 * c + qkm1 * z;
        pk = pkm1 * c + pkm2 * ax;
        qk = qkm1 * c + qkm2 * yc;
        if (qk != 0) {
            r = pk / qk; t = fabs((ans - r) / r);
            ans = r;
            if (t < MACHEP) break;
        }
        pkm2 = pkm1; pkm1 = pk; qkm2 = qkm1; qkm1 = qk;
        if (fabs(pk) > MAXLOG) {
            pkm2 *= MACHEP; pkm1 *= MACHEP; qkm2 *= MACHEP; qkm1 *= MACHEP;
        }
    }
    return ans * ax / a;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double a, double x) {
    return igam(a, x);
}
#ifdef __cplusplus
}
#endif