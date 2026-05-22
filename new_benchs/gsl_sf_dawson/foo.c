#include <math.h>
static double polevl_local(double x, const double c[], int n) { double r=0; for(int i=n;i>=0;i--) r=r*x+c[i]; return r; }
static double p1evl_local(double x, const double c[], int n) { double r=x; for(int i=n-1;i>=0;i--) r=r*x+c[i]; return r; }
static const double A[] = { 3.0859766306407539e-04, 8.1232520909509918e-03, 8.8273887969888368e-02, 5.0999798632064582e-01, 1.7322600369944562e+00, 3.5045354872096981e+00, 4.0992933656664896e+00, 2.4150711016677074e+00, 5.9826734888086665e-01, 4.8482310072337037e-02 };
static const double B[] = { 1.0, 1.3608270327648913e+01, 8.0833892990669936e+01, 2.7592619357288173e+02, 6.1350765507707718e+02, 9.3178927966840157e+02, 9.8933952688336649e+02, 7.3512476998119693e+02, 3.6772712745452771e+02, 1.1814754609185406e+02, 2.4241155036043020e+01, 2.8845935677939444e+00 };
double gsl_sf_dawson_local(double x) {
    double ax = fabs(x), y;
    if (ax < 0.26) { double x2 = x*x; y = x * (1.0 - 2.0/3.0*x2 + 4.0/15.0*x2*x2 - 8.0/105.0*x2*x2*x2); }
    else if (ax < 2.0) { y = x * polevl_local(x*x, A, 9) / p1evl_local(x*x, B, 11); }
    else if (ax < 4.0) { double z = 1.0/(x*x); y = 0.5/x + z * (0.25/x + z * (0.375/x + z * (0.9375/x + z * (2.8125/x + z * (9.84375/x + z * (37.5/x)))))); }
    else { double z = 1.0/(x*x); y = 0.5/x + z * (0.25/x + z * (0.375/x + z * 0.9375/x)); }
    return (x < 0) ? -y : y;
}
#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0) { return gsl_sf_dawson_local(x0); }
#ifdef __cplusplus
}
#endif