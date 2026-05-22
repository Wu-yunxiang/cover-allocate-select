#include <math.h>

double http_request_router_local(double method_code, double path_hash, double auth_level, double payload_size, double version, int secure) {
    double response_code = 404.0;
    if (version < 1.0) return 505.0;
    if (payload_size < 0.0) return 400.0;
    if (secure == 0 && method_code == 3.0) return 403.0;
    if (method_code == 1.0) {
        if (path_hash < 10.0) response_code = 200.0;
        else if (path_hash < 100.0) response_code = 201.0;
        else if (path_hash < 1000.0) response_code = 301.0;
        else response_code = 404.0;
    } else if (method_code == 2.0) {
        if (auth_level < 0.5) return 401.0;
        if (path_hash < 10.0) response_code = 200.0;
        else if (path_hash < 100.0) response_code = 204.0;
        else response_code = 404.0;
    } else if (method_code == 3.0) {
        if (auth_level < 0.8) return 403.0;
        if (payload_size > 1000.0) response_code = 413.0;
        else if (path_hash < 10.0) response_code = 200.0;
        else if (path_hash < 100.0) response_code = 202.0;
        else response_code = 404.0;
    } else {
        response_code = 405.0;
    }
    return response_code;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5) {
    return http_request_router_local(x0, x1, x2, x3, x4, (int)x5);
}
#ifdef __cplusplus
}
#endif