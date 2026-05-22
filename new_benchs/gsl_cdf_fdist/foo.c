#include <math.h>

static double beta_inc_local(double a, double b, double x) {
    if (x < 0.0 || x > 1.0) return 0.0;
    if (x == 0.0) return 0.0;
    if (x == 1.0) return 1.0;
    double bt = exp(a*log(x) + b*log(1.0-x) - log(a) - log(1.0/(a+b)));
    double ap = a + b, t = (x < (a+1.0)/ap) ? x : 1.0-x;
    double sum = 1.0, term = 1.0;
    for(int n=0; n<120; n++) {
        term *= (a+n)*(ap+n)*t / ((a+n+1.0)*(a+n+1.0));
        sum += term;
        if(fabs(term) < 1e-14*fabs(sum)) break;
    }
    double res = bt * sum / a;
    return (x < (a+1.0)/ap) ? res : 1.0 - res;
}

double gsl_cdf_fdist_P(double x, double d1, double d2) {
    if (d1 <= 0.0 || d2 <= 0.0 || x < 0.0) return 0.0;
    if (x == 0.0) return 0.0;
    double t = d1 * x / (d1 * x + d2);
    return beta_inc_local(d1/2.0, d2/2.0, t);
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2) { return gsl_cdf_fdist_P(x0, x1, x2); }
#ifdef __cplusplus
}
#endif