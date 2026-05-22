#include <math.h>

double ecu_control_local(double rpm, double map_kpa, double coolant_temp, double iat, double throttle_pos, double o2_volt, double knock_level, double mode, double load_factor) {
    double base_pw = 0.0, enrich = 0.0, spark_adv = 15.0, status = 0.0;
    if (rpm < 200.0 || rpm > 8000.0) return -999.0;
    if (coolant_temp < -40.0 || coolant_temp > 150.0) return -888.0;
    if (mode == 0.0) { status = 1.0; base_pw = 1.5; }
    else if (mode == 1.0) {
        if (coolant_temp < 40.0) { base_pw = 3.0; enrich = 0.8; }
        else if (coolant_temp < 80.0) { base_pw = 2.2; enrich = 0.3; }
        else { base_pw = 1.8; enrich = 0.0; }
        if (throttle_pos > 80.0) { enrich += 0.5; status = 2.0; }
        else if (throttle_pos < 5.0 && rpm > 1500.0) { status = 3.0; base_pw = 0.0; }
        else { status = 4.0; }
    } else {
        base_pw = map_kpa * 0.05 + rpm * 0.001;
        if (o2_volt > 0.8) base_pw *= 0.95;
        else if (o2_volt < 0.2) base_pw *= 1.05;
        if (knock_level > 0.7) { spark_adv -= 5.0; status = 5.0; }
        else if (knock_level < 0.3) { spark_adv += 2.0; status = 6.0; }
        else { spark_adv = 15.0; status = 7.0; }
    }
    if (load_factor > 1.2) base_pw *= 1.1;
    else if (load_factor < 0.8) base_pw *= 0.9;
    double final_pw = base_pw + enrich;
    if (final_pw < 0.5) final_pw = 0.5;
    if (final_pw > 12.0) final_pw = 12.0;
    return final_pw * 10.0 + spark_adv + status;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8) {
    return ecu_control_local(x0, x1, x2, x3, x4, x5, x6, x7, x8);
}
#ifdef __cplusplus
}
#endif