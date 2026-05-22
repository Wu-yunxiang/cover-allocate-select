#include <math.h>

double supply_chain_optimizer_local(double stock, double demand, double lead_time, double cost, double discount_thresh, int strategy) {
    double order_qty = 0.0;
    if (demand < 0.0 || lead_time < 0.0) return -1.0;
    double reorder_point = demand * lead_time * 1.2;
    if (stock > reorder_point) return 0.0;
    if (strategy == 0) {
        order_qty = demand * lead_time + 10.0;
    } else if (strategy == 1) {
        order_qty = sqrt((2.0 * demand * cost) / (cost * 0.1));
        if (order_qty < 5.0) order_qty = 5.0;
    } else {
        if (demand > discount_thresh) order_qty = demand * lead_time * 2.0;
        else order_qty = demand * lead_time;
        if (order_qty > 500.0) order_qty = 500.0;
    }
    double total_cost = order_qty * cost;
    if (order_qty > discount_thresh) total_cost *= 0.9;
    if (lead_time > 7.0) total_cost += order_qty * 0.5;
    if (stock < 0.0) total_cost += 100.0;
    return total_cost;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return supply_chain_optimizer_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif