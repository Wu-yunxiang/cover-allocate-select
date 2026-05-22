int fsm_engine(int current_state, int event) {
    switch (current_state) {
        case 0: if (event == 1) return 1; else if (event == 2) return 3; break;
        case 1: if (event == 3) return 0; else if (event == 4) return 2; else if (event == 5) return 4; break;
        case 2: if (event == 6) return 1; else if (event == 7) return 0; break;
        case 3: if (event == 8) return 1; else return 0; break;
        case 4: if (event == 9) return 0; else return 4; break;
        default: return 0;
    }
    return current_state;
}

#ifdef __cplusplus
extern "C" {
#endif
double coverme_target_function(double x0, double x1) {
    return (double)fsm_engine((int)x0, (int)x1);
}
#ifdef __cplusplus
}
#endif