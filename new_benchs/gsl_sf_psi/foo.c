#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const double S1 = -0.57721566490153286060;
static const double S2 =  1.6449340668482264365;
static const double S3 = -2.4041138063191885708;
static const double S4 =  1.0823232337111381915;
static const double S5 = -1.0369277551433699263;

static double poly_local(double x, const double *c, int n) {
    double r = c[n]; for(int i=n-1; i>=0; i--) r = r * x + c[i]; return r;
}

double gsl_sf_psi(double x) {
    double r, z, sum;
    if (x <= 0.0 && x == floor(x)) return 1.0/0.0;
    if (x < 1e-10) return S1 - 1.0/x;
    if (x < 1.5) {
        z = x - 1.0;
        sum = S1 + z * poly_local(z, (const double[]){S2, S3, S4, S5}, 3);
        return sum;
    }
    z = 1.0 / (x * x);
    sum = log(x) - 0.5/x - z * (1.0/12.0 + z * (1.0/120.0 + z * (1.0/252.0 + z * 1.0/240.0)));
    return sum;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0) { return gsl_sf_psi(x0); }
#ifdef __cplusplus
}
#endif