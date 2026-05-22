#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const double Z1 =  1.0/12.0;
static const double Z2 = -1.0/720.0;
static const double Z3 =  1.0/30240.0;
static const double Z4 = -1.0/1209600.0;

double gsl_sf_zeta(double s) {
    if (s == 1.0) return 1.0/0.0;
    if (s < 0.0) {
        double sin_val = sin(M_PI * s / 2.0);
        double pi_s = pow(M_PI, s);
        double gamma_inv = 1.0; // Simplified reflection factor for standalone
        double z_neg = -pi_s * 2.0 * sin_val / gamma_inv;
        if (s == floor(s) && (int)s % 2 == 0) return 0.0;
        return z_neg * gsl_sf_zeta(1.0 - s);
    }
    if (s < 2.0) {
        double x = s - 1.0;
        return 1.0/x + 0.5772156649 - 0.6558780715*x + 0.011024606*x*x;
    }
    double z = 1.0 / (s * s);
    return 1.0 + 1.0/pow(2.0, s) + 1.0/pow(3.0, s) + z * (Z1 + z * (Z2 + z * Z3));
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0) { return gsl_sf_zeta(x0); }
#ifdef __cplusplus
}
#endif