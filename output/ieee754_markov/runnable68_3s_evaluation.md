# Runnable68 3s Evaluation

- Scope: current-environment runnable68 evaluation
- Result directory: output/ieee754_markov
- Benchmark catalog size: 68
- Evaluated benchmark count: 49
- Successful benchmark count: 49
- Failed benchmark count: 0
- Coverage format: covered/theoretical/total
- Coverage percent is computed against theoretical coverability count.
- `covered/theoretical/total` comes from the first 3s ceiling-measurement run.
- `actual_business_execution_seconds` and `max_core_execution_seconds` come from the second replay run that targets the measured ceiling.

## Results

| Benchmark | Category | Params | Coverage | Covered/Theoretical/Total | actual_business_execution_seconds | max_core_execution_seconds | Measurement Attempts | Replay Attempts | Function | Source | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| nmea_sentence_validator | new_benchs_expanded | 8 | 89.47% | 34/38/38 | 1.525178 | 1.508774 | 1 | 1 | nmea_sentence_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/nmea_sentence_validator/foo.c` | ok |
| protocol_parser | new_benchs_balanced | 6 | 100.00% | 39/39/40 | 0.005740 | 0.002048 | 1 | 1 | protocol_parser_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/protocol_parser/foo.c` | ok |
| pow | fixed | 2 | 93.86% | 107/114/114 | 0.865553 | 0.853372 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_pow/foo.c` | ok |
| fdlibm53_s_nextafter | benchs_math | 2 | 100.00% | 42/42/44 | 0.007517 | 0.004744 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_nextafter/foo.c` | ok |
| fmod | fixed | 2 | 91.67% | 55/60/60 | 0.107931 | 0.098999 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_fmod/foo.c` | ok |
| advanced_battery_mgmt | new_benchs_expanded | 10 | 100.00% | 40/40/40 | 0.007324 | 0.002332 | 1 | 1 | bms_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_battery_mgmt/foo.c` | ok |
| smart_grid_load_balancer | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.007236 | 0.000326 | 1 | 1 | grid_balancer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_grid_load_balancer/foo.c` | ok |
| smart_thermostat_ctrl | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.005224 | 0.000475 | 1 | 1 | thermostat_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_thermostat_ctrl/foo.c` | ok |
| engine_control_unit | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.007838 | 0.003971 | 1 | 1 | ecu_control_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/engine_control_unit/foo.c` | ok |
| industrial_plc_monitor | new_benchs_expanded | 9 | 100.00% | 50/50/50 | 0.007412 | 0.004430 | 1 | 1 | plc_monitor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_plc_monitor/foo.c` | ok |
| autonomous_nav_planner | new_benchs_expanded | 9 | 100.00% | 36/36/36 | 0.006771 | 0.004359 | 1 | 1 | nav_planner_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/autonomous_nav_planner/foo.c` | ok |
| http_request_router | new_benchs_balanced | 6 | 100.00% | 34/34/34 | 0.011091 | 0.007217 | 1 | 1 | http_request_router_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/http_request_router/foo.c` | ok |
| packet_classifier | new_benchs_balanced | 8 | 100.00% | 58/58/58 | 0.009459 | 0.005677 | 1 | 1 | packet_classifier_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/packet_classifier/foo.c` | ok |
| fdlibm53_e_sqrt | benchs_math | 1 | 97.67% | 42/43/46 | 0.007823 | 0.004653 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_sqrt/foo.c` | ok |
| industrial_robot_interpolator | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.006840 | 0.002274 | 1 | 1 | robot_interp_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_robot_interpolator/foo.c` | ok |
| advanced_motion_ctrl | new_benchs_expanded | 9 | 100.00% | 28/28/28 | 0.007355 | 0.002339 | 1 | 1 | motion_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_motion_ctrl/foo.c` | ok |
| path_evaluator | new_benchs_expanded | 6 | 100.00% | 28/28/28 | 0.005873 | 0.000214 | 1 | 1 | path_evaluator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/path_evaluator/foo.c` | ok |
| risk_assessment | new_benchs_balanced | 6 | 100.00% | 30/30/32 | 0.008062 | 0.000274 | 1 | 1 | risk_assessment_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/risk_assessment/foo.c` | ok |
| log_filter | fixed | 6 | 100.00% | 44/44/44 | 0.007211 | 0.004073 | 1 | 1 | log_filter_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/log_filter/foo.c` | ok |
| csv_field_validator | new_benchs_expanded | 6 | 100.00% | 40/40/40 | 0.007093 | 0.003268 | 1 | 1 | csv_field_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/csv_field_validator/foo.c` | ok |
| traffic_light_ctrl | new_benchs_expanded | 6 | 100.00% | 40/40/40 | 0.006973 | 0.004604 | 1 | 1 | traffic_light_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/traffic_light_ctrl/foo.c` | ok |
| hysteresis_ctrl | new_benchs_expanded | 6 | 100.00% | 24/24/24 | 0.006863 | 0.004000 | 1 | 1 | hysteresis_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/hysteresis_ctrl/foo.c` | ok |
| advanced_task_scheduler | new_benchs_expanded | 8 | 100.00% | 42/42/42 | 0.009989 | 0.005373 | 1 | 1 | task_scheduler_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_task_scheduler/foo.c` | ok |
| fdlibm53_s_scalbn | benchs_math | 2 | 100.00% | 16/16/16 | 0.003656 | 0.000204 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_scalbn/foo.c` | ok |
| fdlibm53_e_log | benchs_math | 1 | 100.00% | 22/22/22 | 0.003794 | 0.000200 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_log/foo.c` | ok |
| gsl_cdf_gamma_P | new_benchs_expanded | 3 | 100.00% | 20/20/20 | 0.009883 | 0.007859 | 1 | 1 | gsl_cdf_gamma_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_gamma_P/foo.c` | ok |
| gsl_sf_exp_int_E1 | new_benchs_expanded | 1 | 100.00% | 16/16/16 | 0.005111 | 0.003762 | 1 | 1 | gsl_sf_exp_int_E1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_exp_int_E1/foo.c` | ok |
| safety_interlock_ctrl | new_benchs_expanded | 9 | 100.00% | 48/48/48 | 0.009128 | 0.001282 | 1 | 1 | interlock_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/safety_interlock_ctrl/foo.c` | ok |
| fdlibm53_e_atan2 | benchs_math | 2 | 100.00% | 26/26/26 | 0.004773 | 0.000215 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_atan2/foo.c` | ok |
| battery_state_estimator | new_benchs_balanced | 6 | 100.00% | 29/29/30 | 0.007578 | 0.000436 | 1 | 1 | battery_state_estimator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/battery_state_estimator/foo.c` | ok |
| env_alert_engine | new_benchs_expanded | 6 | 100.00% | 29/29/30 | 0.008699 | 0.000373 | 1 | 1 | env_alert_engine_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/env_alert_engine/foo.c` | ok |
| motor_profile | new_benchs_expanded | 7 | 100.00% | 28/28/28 | 0.005189 | 0.000242 | 1 | 1 | motor_profile_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/motor_profile/foo.c` | ok |
| obstacle_avoidance_nav | new_benchs_expanded | 8 | 100.00% | 26/26/26 | 0.004542 | 0.000279 | 1 | 1 | obstacle_avoidance_nav_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/obstacle_avoidance_nav/foo.c` | ok |
| fdlibm53_k_tan | fdlibm53_expanded | 3 | 100.00% | 15/15/16 | 0.004724 | 0.000183 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_tan/foo.c` | ok |
| supply_chain_optimizer | new_benchs_expanded | 6 | 100.00% | 22/22/22 | 0.004334 | 0.000252 | 1 | 1 | supply_chain_optimizer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/supply_chain_optimizer/foo.c` | ok |
| fdlibm53_s_ceil | fdlibm53_expanded | 1 | 100.00% | 27/27/30 | 0.006038 | 0.000275 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_ceil/foo.c` | ok |
| fdlibm53_s_rint | fdlibm53_expanded | 1 | 100.00% | 20/20/20 | 0.004420 | 0.000218 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint/foo.c` | ok |
| gsl_cdf_beta | new_benchs_expanded | 3 | 100.00% | 18/18/18 | 0.004519 | 0.000215 | 1 | 1 | gsl_cdf_beta_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_beta/foo.c` | ok |
| fdlibm53_s_rint_DB | fdlibm53_expanded | 1 | 100.00% | 20/20/20 | 0.004122 | 0.000193 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint_DB/foo.c` | ok |
| ai_decision | new_benchs_expanded | 4 | 100.00% | 18/18/18 | 0.004024 | 0.000282 | 1 | 1 | ai_decide_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/ai_decision/foo.c` | ok |
| fdlibm53_s_floor | fdlibm53_expanded | 1 | 100.00% | 27/27/30 | 0.007020 | 0.000346 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_floor/foo.c` | ok |
| fdlibm53_e_asin | fdlibm53_expanded | 1 | 100.00% | 13/13/14 | 0.005392 | 0.000262 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_asin/foo.c` | ok |
| sensor_fusion | new_benchs_balanced | 7 | 100.00% | 14/14/14 | 0.004483 | 0.000202 | 1 | 1 | sensor_fusion_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/sensor_fusion/foo.c` | ok |
| fdlibm53_s_expm1 | fdlibm53_expanded | 1 | 100.00% | 41/41/42 | 0.008164 | 0.000301 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_expm1/foo.c` | ok |
| pid_controller | new_benchs_balanced | 13 | 100.00% | 12/12/12 | 0.003778 | 0.000224 | 1 | 1 | PID_update_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/pid_controller/foo.c` | ok |
| fdlibm53_e_hypot | benchs_math | 2 | 100.00% | 22/22/22 | 0.004330 | 0.000307 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_hypot/foo.c` | ok |
| gsl_sf_ellint_RC | new_benchs_expanded | 2 | 100.00% | 34/34/34 | 0.005924 | 0.000260 | 1 | 1 | gsl_sf_ellint_RC_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_ellint_RC/foo.c` | ok |
| audio_eq_processor | new_benchs_expanded | 8 | 100.00% | 26/26/26 | 0.012595 | 0.000260 | 1 | 1 | audio_eq_processor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/audio_eq_processor/foo.c` | ok |
| bldc_commutator | new_benchs_expanded | 6 | 100.00% | 32/32/32 | 0.004863 | 0.000238 | 1 | 1 | bldc_commutator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/bldc_commutator/foo.c` | ok |
