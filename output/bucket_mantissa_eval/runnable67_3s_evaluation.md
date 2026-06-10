# Runnable67 3s Evaluation

- Scope: current-environment runnable67 evaluation
- Result directory: output/bucket_mantissa_eval
- Benchmark catalog size: 67
- Evaluated benchmark count: 67
- Successful benchmark count: 67
- Failed benchmark count: 0
- Coverage format: covered/theoretical/total
- Coverage percent is computed against theoretical coverability count.
- `covered/theoretical/total` comes from the first 3s ceiling-measurement run.
- `actual_business_execution_seconds` and `max_core_execution_seconds` come from the second replay run that targets the measured ceiling.

## Results

| Benchmark | Category | Params | Coverage | Covered/Theoretical/Total | actual_business_execution_seconds | max_core_execution_seconds | Measurement Attempts | Replay Attempts | Function | Source | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| nmea_sentence_validator | new_benchs_expanded | 8 | 86.84% | 33/38/38 | 0.942376 | 0.940264 | 1 | 1 | nmea_sentence_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/nmea_sentence_validator/foo.c` | ok |
| protocol_parser | new_benchs_balanced | 6 | 100.00% | 39/39/40 | 0.011635 | 0.005342 | 1 | 1 | protocol_parser_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/protocol_parser/foo.c` | ok |
| pow | fixed | 2 | 99.12% | 113/114/114 | 2.264036 | 2.258278 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_pow/foo.c` | ok |
| fdlibm53_s_nextafter | benchs_math | 2 | 100.00% | 42/42/44 | 0.007446 | 0.000387 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_nextafter/foo.c` | ok |
| fmod | fixed | 2 | 93.33% | 56/60/60 | 0.047942 | 0.033818 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_fmod/foo.c` | ok |
| advanced_battery_mgmt | new_benchs_expanded | 10 | 100.00% | 40/40/40 | 0.009022 | 0.005811 | 1 | 1 | bms_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_battery_mgmt/foo.c` | ok |
| smart_grid_load_balancer | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.006795 | 0.002687 | 1 | 1 | grid_balancer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_grid_load_balancer/foo.c` | ok |
| smart_thermostat_ctrl | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.005614 | 0.000642 | 1 | 1 | thermostat_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_thermostat_ctrl/foo.c` | ok |
| engine_control_unit | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.007575 | 0.004728 | 1 | 1 | ecu_control_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/engine_control_unit/foo.c` | ok |
| industrial_plc_monitor | new_benchs_expanded | 9 | 100.00% | 50/50/50 | 0.008403 | 0.002683 | 1 | 1 | plc_monitor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_plc_monitor/foo.c` | ok |
| autonomous_nav_planner | new_benchs_expanded | 9 | 100.00% | 36/36/36 | 0.009244 | 0.006756 | 1 | 1 | nav_planner_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/autonomous_nav_planner/foo.c` | ok |
| http_request_router | new_benchs_balanced | 6 | 100.00% | 34/34/34 | 0.008083 | 0.005677 | 1 | 1 | http_request_router_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/http_request_router/foo.c` | ok |
| packet_classifier | new_benchs_balanced | 8 | 100.00% | 58/58/58 | 0.007812 | 0.003883 | 1 | 1 | packet_classifier_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/packet_classifier/foo.c` | ok |
| fdlibm53_e_sqrt | benchs_math | 1 | 97.67% | 42/43/46 | 0.009551 | 0.006195 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_sqrt/foo.c` | ok |
| industrial_robot_interpolator | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.006273 | 0.003264 | 1 | 1 | robot_interp_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_robot_interpolator/foo.c` | ok |
| advanced_motion_ctrl | new_benchs_expanded | 9 | 100.00% | 28/28/28 | 0.005969 | 0.004252 | 1 | 1 | motion_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_motion_ctrl/foo.c` | ok |
| path_evaluator | new_benchs_expanded | 6 | 100.00% | 28/28/28 | 0.004546 | 0.000264 | 1 | 1 | path_evaluator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/path_evaluator/foo.c` | ok |
| risk_assessment | new_benchs_balanced | 6 | 100.00% | 30/30/32 | 0.009498 | 0.000354 | 1 | 1 | risk_assessment_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/risk_assessment/foo.c` | ok |
| log_filter | fixed | 6 | 100.00% | 44/44/44 | 0.008593 | 0.005973 | 1 | 1 | log_filter_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/log_filter/foo.c` | ok |
| csv_field_validator | new_benchs_expanded | 6 | 100.00% | 40/40/40 | 0.005319 | 0.000483 | 1 | 1 | csv_field_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/csv_field_validator/foo.c` | ok |
| traffic_light_ctrl | new_benchs_expanded | 6 | 100.00% | 40/40/40 | 0.006478 | 0.000525 | 1 | 1 | traffic_light_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/traffic_light_ctrl/foo.c` | ok |
| hysteresis_ctrl | new_benchs_expanded | 6 | 100.00% | 24/24/24 | 0.006175 | 0.002496 | 1 | 1 | hysteresis_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/hysteresis_ctrl/foo.c` | ok |
| advanced_task_scheduler | new_benchs_expanded | 8 | 100.00% | 42/42/42 | 0.007332 | 0.003925 | 1 | 1 | task_scheduler_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_task_scheduler/foo.c` | ok |
| fdlibm53_s_scalbn | benchs_math | 2 | 100.00% | 16/16/16 | 0.003652 | 0.000221 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_scalbn/foo.c` | ok |
| fdlibm53_e_log | benchs_math | 1 | 100.00% | 22/22/22 | 0.004242 | 0.000285 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_log/foo.c` | ok |
| gsl_cdf_gamma_P | new_benchs_expanded | 3 | 100.00% | 20/20/20 | 0.016088 | 0.011836 | 1 | 1 | gsl_cdf_gamma_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_gamma_P/foo.c` | ok |
| gsl_sf_exp_int_E1 | new_benchs_expanded | 1 | 100.00% | 16/16/16 | 0.004681 | 0.002179 | 1 | 1 | gsl_sf_exp_int_E1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_exp_int_E1/foo.c` | ok |
| safety_interlock_ctrl | new_benchs_expanded | 9 | 100.00% | 48/48/48 | 0.006350 | 0.000657 | 1 | 1 | interlock_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/safety_interlock_ctrl/foo.c` | ok |
| fdlibm53_e_atan2 | benchs_math | 2 | 100.00% | 26/26/26 | 0.004663 | 0.000252 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_atan2/foo.c` | ok |
| battery_state_estimator | new_benchs_balanced | 6 | 100.00% | 29/29/30 | 0.006372 | 0.001020 | 1 | 1 | battery_state_estimator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/battery_state_estimator/foo.c` | ok |
| env_alert_engine | new_benchs_expanded | 6 | 100.00% | 29/29/30 | 0.007668 | 0.000478 | 1 | 1 | env_alert_engine_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/env_alert_engine/foo.c` | ok |
| motor_profile | new_benchs_expanded | 7 | 100.00% | 28/28/28 | 0.005143 | 0.000315 | 1 | 1 | motor_profile_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/motor_profile/foo.c` | ok |
| obstacle_avoidance_nav | new_benchs_expanded | 8 | 100.00% | 26/26/26 | 0.004938 | 0.000302 | 1 | 1 | obstacle_avoidance_nav_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/obstacle_avoidance_nav/foo.c` | ok |
| fdlibm53_k_tan | fdlibm53_expanded | 3 | 100.00% | 15/15/16 | 0.006753 | 0.004217 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_tan/foo.c` | ok |
| supply_chain_optimizer | new_benchs_expanded | 6 | 100.00% | 22/22/22 | 0.008766 | 0.000440 | 1 | 1 | supply_chain_optimizer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/supply_chain_optimizer/foo.c` | ok |
| fdlibm53_s_ceil | fdlibm53_expanded | 1 | 100.00% | 27/27/30 | 0.005694 | 0.000291 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_ceil/foo.c` | ok |
| fdlibm53_s_rint | fdlibm53_expanded | 1 | 100.00% | 20/20/20 | 0.005354 | 0.000445 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint/foo.c` | ok |
| gsl_cdf_beta | new_benchs_expanded | 3 | 100.00% | 18/18/18 | 0.005820 | 0.000743 | 1 | 1 | gsl_cdf_beta_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_beta/foo.c` | ok |
| fdlibm53_s_rint_DB | fdlibm53_expanded | 1 | 100.00% | 20/20/20 | 0.005645 | 0.000329 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint_DB/foo.c` | ok |
| ai_decision | new_benchs_expanded | 4 | 100.00% | 18/18/18 | 0.005020 | 0.000239 | 1 | 1 | ai_decide_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/ai_decision/foo.c` | ok |
| fdlibm53_s_floor | fdlibm53_expanded | 1 | 100.00% | 27/27/30 | 0.007503 | 0.000427 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_floor/foo.c` | ok |
| fdlibm53_e_asin | fdlibm53_expanded | 1 | 100.00% | 13/13/14 | 0.005700 | 0.000639 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_asin/foo.c` | ok |
| sensor_fusion | new_benchs_balanced | 7 | 100.00% | 14/14/14 | 0.005027 | 0.000260 | 1 | 1 | sensor_fusion_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/sensor_fusion/foo.c` | ok |
| fdlibm53_s_expm1 | fdlibm53_expanded | 1 | 100.00% | 41/41/42 | 0.007803 | 0.000645 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_expm1/foo.c` | ok |
| pid_controller | new_benchs_balanced | 13 | 100.00% | 12/12/12 | 0.005789 | 0.000296 | 1 | 1 | PID_update_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/pid_controller/foo.c` | ok |
| fdlibm53_e_hypot | benchs_math | 2 | 100.00% | 22/22/22 | 0.008906 | 0.000610 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_hypot/foo.c` | ok |
| gsl_sf_ellint_RC | new_benchs_expanded | 2 | 100.00% | 34/34/34 | 0.011996 | 0.000771 | 1 | 1 | gsl_sf_ellint_RC_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_ellint_RC/foo.c` | ok |
| audio_eq_processor | new_benchs_expanded | 8 | 100.00% | 26/26/26 | 0.008108 | 0.000508 | 1 | 1 | audio_eq_processor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/audio_eq_processor/foo.c` | ok |
| bldc_commutator | new_benchs_expanded | 6 | 100.00% | 32/32/32 | 0.005891 | 0.000402 | 1 | 1 | bldc_commutator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/bldc_commutator/foo.c` | ok |
| gsl_sf_hyperg_1F1 | new_benchs_expanded | 3 | 100.00% | 24/24/24 | 0.007298 | 0.000518 | 1 | 1 | gsl_sf_hyperg_1F1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_hyperg_1F1/foo.c` | ok |
| fdlibm53_s_ilogb | fdlibm53_expanded | 1 | 100.00% | 12/12/12 | 0.004710 | 0.000231 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_ilogb/foo.c` | ok |
| fdlibm53_s_log1p | benchs_math | 1 | 91.67% | 33/36/36 | 0.006774 | 0.000491 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_log1p/foo.c` | ok |
| gsl_cdf_fdist | new_benchs_expanded | 3 | 100.00% | 16/16/16 | 0.004865 | 0.000262 | 1 | 1 | beta_inc_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_fdist/foo.c` | ok |
| fdlibm53_e_j0 | fdlibm53_expanded | 1 | 100.00% | 17/17/18 | 0.005126 | 0.000326 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_j0/foo.c` | ok |
| fdlibm53_s_tanh | fdlibm53_expanded | 1 | 100.00% | 12/12/12 | 0.004337 | 0.000183 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_tanh/foo.c` | ok |
| collision_resolver | new_benchs_expanded | 12 | 100.00% | 8/8/8 | 0.004257 | 0.000247 | 1 | 1 | collision_resolver_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/collision_resolver/foo.c` | ok |
| fdlibm53_k_cos | fdlibm53_expanded | 2 | 100.00% | 7/7/8 | 0.005341 | 0.000393 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_cos/foo.c` | ok |
| expml | new_benchs_expanded | 1 | 100.00% | 21/21/22 | 0.007826 | 0.000325 | 1 | 1 | expm1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/expml/foo.c` | ok |
| fdlibm53_e_atanh | fdlibm53_expanded | 1 | 100.00% | 11/11/12 | 0.005475 | 0.000289 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_atanh/foo.c` | ok |
| trajectory_validator | new_benchs_balanced | 7 | 100.00% | 28/28/28 | 0.004355 | 0.000309 | 1 | 1 | trajectory_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/trajectory_validator/foo.c` | ok |
| fdlibm53_s_atan | benchs_math | 1 | 96.15% | 25/26/26 | 0.086558 | 0.080008 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_atan/foo.c` | ok |
| order_matcher | new_benchs_balanced | 7 | 100.00% | 24/24/24 | 0.005497 | 0.000351 | 1 | 1 | order_matcher_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/order_matcher/foo.c` | ok |
| fdlibm53_e_acos | benchs_math | 1 | 100.00% | 12/12/12 | 0.004624 | 0.000285 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_acos/foo.c` | ok |
| gsl_sf_lambert_W0 | new_benchs_expanded | 1 | 100.00% | 12/12/12 | 0.004505 | 0.000269 | 1 | 1 | gsl_sf_lambert_W0_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_lambert_W0/foo.c` | ok |
| iir_filter | new_benchs_balanced | 13 | 100.00% | 10/10/10 | 0.007037 | 0.000200 | 1 | 1 | iir_filter_step_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/iir_filter/foo.c` | ok |
| fdlibm53_k_sin | fdlibm53_expanded | 3 | 100.00% | 5/5/6 | 0.005476 | 0.000229 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_sin/foo.c` | ok |
| fdlibm53_e_exp | benchs_math | 1 | 95.83% | 23/24/24 | 0.007594 | 0.003687 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_exp/foo.c` | ok |
