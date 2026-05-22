#include <math.h>
#include <float.h>

double gsl_sf_ellint_RC_local(double x, double y) {
    if (x < 0.0) return 0.0;
    if (y < 0.0) return 0.0;
    if (x == 0.0 && y == 0.0) return 0.0;
    if (y == 0.0) return sqrt(x > 1e-300 ? 1.5707963267948966 / sqrt(x) : 1e150);
    if (x == 0.0) return log(4.0 * x / y) * 0.5 / sqrt(y);
    double x0 = x, y0 = y;
    if (x0 > 1.0 && y0 > 1.0) { x0 = 1.0 / x; y0 = 1.0 / y; }
    else if (x0 < 1e-20) { x0 = 1e-20; }
    else if (y0 < 1e-20) { y0 = 1e-20; }
    double mu = (x0 + y0 + y0) * 0.3333333333333333;
    double xn = x0, yn = y0, lam = 0.0;
    int iter = 0;
    while (fabs(yn - xn) > 1e-12 * mu && iter < 50) {
        lam = 2.0 * sqrt(xn) * sqrt(yn) + yn;
        xn = 0.25 * (xn + lam);
        yn = 0.25 * (yn + lam);
        mu = (xn + yn + yn) * 0.3333333333333333;
        iter++;
    }
    double res;
    if (yn > xn) res = 1.0 / sqrt(yn);
    else if (xn > 0.0) res = 1.0 / sqrt(xn);
    else res = 0.0;
    if (iter > 0) res *= pow(mu, -0.5);
    if (x > 1.0 && y > 1.0) res *= 1.0 / sqrt(x * y);
    return res;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1) { return gsl_sf_ellint_RC_local(x0, x1); }
#ifdef __cplusplus
}
#endif