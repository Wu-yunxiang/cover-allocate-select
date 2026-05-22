#include <math.h>

double task_scheduler_local(double cpu_load, double mem_usage, double io_wait, double task_prio, double deadline, double power_state, double queue_len, double affinity) {
    double exec_time = 0.0;
    double penalty = 0.0;
    if (cpu_load > 95.0 || mem_usage > 90.0) return -1.0;
    if (deadline < 0.0) return -2.0;
    if (power_state < 0.5) {
        exec_time = 5.0;
        if (task_prio > 7.0) { exec_time = 3.0; penalty += 2.0; }
        else if (task_prio > 3.0) { exec_time = 4.0; penalty += 5.0; }
        else { exec_time = 6.0; penalty += 10.0; }
    } else if (power_state < 1.5) {
        double base = cpu_load * 0.02 + io_wait * 0.1;
        if (task_prio > 8.0) exec_time = base * 0.5;
        else if (task_prio > 4.0) exec_time = base * 0.8;
        else exec_time = base * 1.2;
        if (queue_len > 10.0) exec_time += queue_len * 0.05;
    } else {
        double base = cpu_load * 0.01 + io_wait * 0.05;
        if (affinity > 0.0) base *= 0.9;
        if (task_prio > 5.0) exec_time = base * 0.7;
        else exec_time = base * 1.0;
        if (deadline < 10.0) exec_time *= 1.5;
    }
    if (mem_usage > 70.0 && task_prio < 5.0) penalty += 8.0;
    else if (mem_usage > 85.0) penalty += 15.0;
    if (io_wait > 30.0) {
        if (task_prio > 6.0) exec_time += 2.0;
        else exec_time += 5.0;
    }
    if (queue_len > 20.0) penalty += 12.0;
    else if (queue_len > 10.0) penalty += 5.0;
    double score = exec_time + penalty;
    if (score > 50.0) return -3.0;
    return score;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7) {
    return task_scheduler_local(x0, x1, x2, x3, x4, x5, x6, x7);
}
#ifdef __cplusplus
}
#endif