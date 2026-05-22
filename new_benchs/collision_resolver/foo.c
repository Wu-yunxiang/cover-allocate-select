#include <math.h>

double collision_resolver_local(double x1, double y1, double r1, double vx1, double vy1, double m1, double x2, double y2, double r2, double vx2, double vy2, double m2) {
    double dx = x2 - x1, dy = y2 - y1;
    double dist_sq = dx*dx + dy*dy;
    double min_dist = r1 + r2;
    if (dist_sq >= min_dist*min_dist || dist_sq < 1e-12) return 0.0;
    double dist = sqrt(dist_sq);
    double nx = dx / dist, ny = dy / dist;
    double rel_vx = vx2 - vx1, rel_vy = vy2 - vy1;
    double rel_vn = rel_vx*nx + rel_vy*ny;
    if (rel_vn > 0.0) return 0.0;
    double total_mass = m1 + m2;
    if (total_mass < 1e-6) return 0.0;
    double impulse = -(1.0 + 0.8) * rel_vn / total_mass;
    double new_vx1 = vx1 - impulse * m2 * nx;
    double new_vy1 = vy1 - impulse * m2 * ny;
    double new_vx2 = vx2 + impulse * m1 * nx;
    double new_vy2 = vy2 + impulse * m1 * ny;
    return sqrt((new_vx1-new_vx2)*(new_vx1-new_vx2) + (new_vy1-new_vy2)*(new_vy1-new_vy2));
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, double x8, double x9, double x10, double x11) {
    return collision_resolver_local(x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11);
}
#ifdef __cplusplus
}
#endif