double ai_decide_local(double health, double ammo, double distance, int enemy_visible) {
    if (health < 0.2) {
        if (ammo > 0.3) return 1.0; else return 2.0;
    }
    if (!enemy_visible) {
        if (distance < 5.0) return 3.0; else return 4.0;
    }
    if (distance < 2.0) {
        if (ammo > 0.5) return 5.0; else return 6.0;
    } else if (distance < 10.0) {
        if (ammo > 0.7) return 7.0; else return 8.0;
    } else {
        if (ammo > 0.9) return 9.0; else return 10.0;
    }
    return 0.0;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1, double x2, double x3) {
    return ai_decide_local(x0, x1, x2, (int)x3);
}
#ifdef __cplusplus
}
#endif