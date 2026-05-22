#include <math.h>

double packet_classifier_local(double src_port, double dst_port, double proto, double pkt_len, double flags, double ttl, double priority, double zone) {
    double action = 0.0;
    double score = 0.0;
    if (ttl < 1.0) return -1.0;
    if (pkt_len < 20.0 || pkt_len > 9000.0) return -2.0;
    if (proto < 0.5) {
        if (dst_port < 1024.0) {
            if (zone > 2.0) score += 5.0;
            else if (zone > 1.0) score += 2.0;
            if (flags > 4.0) {
                if (pkt_len < 60.0) score += 10.0;
                else score += 3.0;
            } else if (flags < 2.0) score += 1.0;
            else score -= 1.0;
        } else if (dst_port < 5000.0) {
            score += (priority > 5.0) ? 3.0 : 1.0;
            if (pkt_len > 1500.0) score -= 2.0;
        } else {
            if (zone < 1.0) score = -5.0;
            else score += 0.5;
        }
    } else if (proto < 1.5) {
        if (dst_port < 53.0) {
            score += 4.0;
            if (pkt_len > 512.0) score -= 3.0;
        } else if (dst_port < 1000.0) {
            score += 2.0;
            if (ttl < 30.0) score -= 2.0;
        } else {
            score += (priority > 3.0) ? 1.0 : -1.0;
        }
    } else {
        if (flags > 0.0) score += 5.0;
        else if (pkt_len < 100.0) score += 1.0;
        else score -= 2.0;
        if (zone > 3.0) score *= 0.5;
    }
    if (priority > 8.0) score += 10.0;
    else if (priority > 5.0) score += 5.0;
    else if (priority < 1.0) score -= 5.0;
    if (score > 15.0) action = 3.0;
    else if (score > 5.0) action = 2.0;
    else if (score > -5.0) action = 1.0;
    else action = 0.0;
    return action;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7) {
    return packet_classifier_local(x0, x1, x2, x3, x4, x5, x6, x7);
}
#ifdef __cplusplus
}
#endif