#include <math.h>

double risk_assessment_local(double pos_size, double volatility, double margin_ratio, double leverage, double liquidity, double tolerance) {
    double risk_score = 0.0;
    if (pos_size < 0.0 || volatility < 0.0) return -1.0;
    if (margin_ratio < 0.1) return -2.0;
    if (leverage > 10.0) {
        if (volatility > 0.5) risk_score += 50.0;
        else if (volatility > 0.2) risk_score += 30.0;
        else risk_score += 10.0;
    } else if (leverage > 5.0) {
        risk_score += (volatility > 0.3) ? 20.0 : 5.0;
    }
    if (margin_ratio < 0.3) risk_score += 15.0;
    else if (margin_ratio < 0.5) risk_score += 5.0;
    if (liquidity < 0.2) risk_score *= 1.5;
    else if (liquidity < 0.5) risk_score *= 1.2;
    if (tolerance > 0.8) risk_score *= 0.8;
    else if (tolerance > 0.5) risk_score *= 0.9;
    if (risk_score > 100.0) return 100.0;
    if (risk_score < 0.0) return 0.0;
    return risk_score;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return risk_assessment_local(x0, x1, x2, x3, x4, x5);
}
#ifdef __cplusplus
}
#endif