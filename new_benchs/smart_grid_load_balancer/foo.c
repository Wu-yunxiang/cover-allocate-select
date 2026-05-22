#include <math.h>

double grid_balancer_local(double freq, double load_pct, double gen_cap, double batt_soc, double price_sig, double priority_mask, double reserve_req, double mode, double emergency) {
    double dispatch = 0.0, shed = 0.0, score = 0.0;
    if (emergency > 0.5) return 999.0;
    if (freq < 49.5 || freq > 50.5) return -50.0;
    if (mode < 0.5) { dispatch = 0.0; score = 1.0; }
    else if (mode < 1.5) {
        if (load_pct > 90.0) {
            if (priority_mask > 2.0) shed = load_pct * 0.3;
            else if (priority_mask > 1.0) shed = load_pct * 0.15;
            else shed = load_pct * 0.05;
            dispatch = -shed; score = 2.0;
        } else if (load_pct < 40.0) {
            if (batt_soc < 80.0) dispatch = (100.0 - batt_soc) * 0.5;
            else dispatch = 0.0;
            score = 3.0;
        } else {
            dispatch = gen_cap * 0.8;
            score = 4.0;
        }
    } else {
        double base = price_sig > 0.7 ? -2.0 : (price_sig < 0.3 ? 2.0 : 0.0);
        if (batt_soc > 70.0 && price_sig < 0.4) base += 3.0;
        else if (batt_soc < 20.0 && price_sig > 0.6) base -= 3.0;
        if (reserve_req > load_pct * 0.2) base += 1.5;
        dispatch = base * gen_cap * 0.1;
        score = 5.0;
    }
    if (dispatch > 50.0) dispatch = 50.0;
    else if (dispatch < -50.0) dispatch = -50.0;
    return dispatch + score * 10.0;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return grid_balancer_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif