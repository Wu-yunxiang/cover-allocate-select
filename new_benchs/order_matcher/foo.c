double order_matcher_local(double bid, double ask, double qty, double last, double fee, int side, int type) {
    double exec_price = 0.0, fill_qty = 0.0;
    if (qty <= 0.0 || fee < 0.0) return 0.0;
    if (side == 0) {
        if (type == 0) exec_price = ask;
        else exec_price = (bid < ask) ? 0.0 : ask;
        if (exec_price == 0.0) return 0.0;
        if (exec_price > last * 1.1) return 0.0;
        fill_qty = qty;
    } else {
        if (type == 0) exec_price = bid;
        else exec_price = (ask > bid) ? 0.0 : bid;
        if (exec_price == 0.0) return 0.0;
        if (exec_price < last * 0.9) return 0.0;
        fill_qty = qty;
    }
    double net = exec_price * fill_qty * (1.0 - fee);
    return (fill_qty > 0) ? net : 0.0;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6) {
    return order_matcher_local(x0, x1, x2, x3, x4, (int)x5, (int)x6);
}
#ifdef __cplusplus
}
#endif