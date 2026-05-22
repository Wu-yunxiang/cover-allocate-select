#include <math.h>
#include <float.h>
#include <stdint.h>

#define LN2 0.6931471805599453094172321214581765680755001343602552

static int fpclassify_double(double x) {
    union { double f; uint64_t i; } u = {x};
    uint64_t e = (u.i >> 52) & 0x7ff;
    if (e == 0) return (u.i << 1) ? 3 : 2;
    if (e == 0x7ff) return (u.i << 12) ? 0 : 1;
    return 4;
}

static double expm1_local(double x) {
    double y, z;
    uint32_t hx = ((union{double f; uint64_t i;}){x}).i >> 32;
    uint32_t lx = ((union{double f; uint64_t i;}){x}).i;
    int k, sign = hx >> 31;
    
    if (fpclassify_double(x) <= 1) return x + x;
    if (x == 0) return 0;
    
    if (sign && hx >= 0xc086232b) return -1;
    if (!sign && hx >= 0x4086232b) return INFINITY;
    
    if (hx < 0x3f500000) {
        if ((hx|lx) == 0) return x;
        return x + 0.5*x*x;
    }
    
    k = 0;
    if (hx < 0x3fd62e42 || hx >= 0x3ff00000) {
        k = (int)((x + 0.5*LN2) / LN2);
        x -= k * LN2;
    }
    
    z = x * x;
    y = x * (1.0 + x * (0.5 + x * (1.0/6.0 + x * (1.0/24.0 + x * (1.0/120.0)))));
    
    if (k == 0) return y + z * (0.5 + x * (1.0/6.0 + x * (1.0/24.0)));
    
    double scale = ldexp(1.0, k);
    return scale * (1.0 + y) - 1.0;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x) {
    return expm1_local(x);
}
#ifdef __cplusplus
}
#endif