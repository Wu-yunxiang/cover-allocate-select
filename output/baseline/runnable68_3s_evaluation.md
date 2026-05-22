# Runnable68 3s Evaluation

- Scope: current-environment runnable68 evaluation
- Result directory: output/baseline
- Benchmark catalog size: 68
- Evaluated benchmark count: 68
- Successful benchmark count: 68
- Failed benchmark count: 0
- Coverage format: covered/theoretical/total
- Coverage percent is computed against theoretical coverability count.
- `covered/theoretical/total` comes from the first 3s ceiling-measurement run.
- `actual_business_execution_seconds` and `max_core_execution_seconds` come from the second replay run that targets the measured ceiling.

## Results

| Benchmark | Category | Params | Coverage | Covered/Theoretical/Total | actual_business_execution_seconds | max_core_execution_seconds | Measurement Attempts | Replay Attempts | Function | Source | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|
| nmea_sentence_validator | new_benchs_expanded | 8 | 86.84% | 33/38/38 | 0.659770 | 0.645476 | 3 | 1 | nmea_sentence_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/nmea_sentence_validator/foo.c` | ok |
| protocol_parser | new_benchs_balanced | 6 | 100.00% | 39/39/40 | 0.225214 | 0.214505 | 1 | 1 | protocol_parser_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/protocol_parser/foo.c` | ok |
| pow | fixed | 2 | 96.49% | 110/114/114 | 0.141407 | 0.131730 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_pow/foo.c` | ok |
| fdlibm53_s_nextafter | benchs_math | 2 | 100.00% | 42/42/44 | 0.056510 | 0.045576 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_nextafter/foo.c` | ok |
| fmod | fixed | 2 | 98.33% | 59/60/60 | 0.071373 | 0.031706 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_fmod/foo.c` | ok |
| advanced_battery_mgmt | new_benchs_expanded | 10 | 100.00% | 40/40/40 | 0.017735 | 0.013233 | 1 | 1 | bms_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_battery_mgmt/foo.c` | ok |
| smart_grid_load_balancer | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.020939 | 0.017931 | 1 | 1 | grid_balancer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_grid_load_balancer/foo.c` | ok |
| smart_thermostat_ctrl | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.019117 | 0.015682 | 1 | 1 | thermostat_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_thermostat_ctrl/foo.c` | ok |
| engine_control_unit | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.019628 | 0.015203 | 1 | 1 | ecu_control_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/engine_control_unit/foo.c` | ok |
| industrial_plc_monitor | new_benchs_expanded | 9 | 100.00% | 50/50/50 | 0.019889 | 0.016601 | 1 | 1 | plc_monitor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_plc_monitor/foo.c` | ok |
| autonomous_nav_planner | new_benchs_expanded | 9 | 100.00% | 36/36/36 | 0.021459 | 0.015715 | 1 | 1 | nav_planner_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/autonomous_nav_planner/foo.c` | ok |
| http_request_router | new_benchs_balanced | 6 | 100.00% | 34/34/34 | 0.019773 | 0.016937 | 1 | 1 | http_request_router_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/http_request_router/foo.c` | ok |
| packet_classifier | new_benchs_balanced | 8 | 100.00% | 58/58/58 | 0.019532 | 0.015048 | 1 | 1 | packet_classifier_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/packet_classifier/foo.c` | ok |
| fdlibm53_e_sqrt | benchs_math | 1 | 97.67% | 42/43/46 | 0.016276 | 0.012496 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_sqrt/foo.c` | ok |
| industrial_robot_interpolator | new_benchs_expanded | 9 | 100.00% | 38/38/38 | 0.017981 | 0.014737 | 1 | 1 | robot_interp_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_robot_interpolator/foo.c` | ok |
| advanced_motion_ctrl | new_benchs_expanded | 9 | 100.00% | 28/28/28 | 0.017159 | 0.007614 | 1 | 1 | motion_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_motion_ctrl/foo.c` | ok |
| path_evaluator | new_benchs_expanded | 6 | 100.00% | 28/28/28 | 0.015763 | 0.009911 | 1 | 1 | path_evaluator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/path_evaluator/foo.c` | ok |
| risk_assessment | new_benchs_balanced | 6 | 100.00% | 30/30/32 | 0.016616 | 0.003984 | 1 | 1 | risk_assessment_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/risk_assessment/foo.c` | ok |
| log_filter | fixed | 6 | 100.00% | 44/44/44 | 0.016404 | 0.013197 | 1 | 1 | log_filter_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/log_filter/foo.c` | ok |
| csv_field_validator | new_benchs_expanded | 6 | 100.00% | 40/40/40 | 0.016359 | 0.012083 | 1 | 1 | csv_field_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/csv_field_validator/foo.c` | ok |
| traffic_light_ctrl | new_benchs_expanded | 6 | 100.00% | 40/40/40 | 0.014546 | 0.011986 | 1 | 1 | traffic_light_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/traffic_light_ctrl/foo.c` | ok |
| hysteresis_ctrl | new_benchs_expanded | 6 | 100.00% | 24/24/24 | 0.013392 | 0.011643 | 1 | 1 | hysteresis_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/hysteresis_ctrl/foo.c` | ok |
| advanced_task_scheduler | new_benchs_expanded | 8 | 100.00% | 42/42/42 | 0.016673 | 0.011629 | 1 | 1 | task_scheduler_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_task_scheduler/foo.c` | ok |
| fdlibm53_s_scalbn | benchs_math | 2 | 100.00% | 16/16/16 | 0.015674 | 0.012759 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_scalbn/foo.c` | ok |
| fdlibm53_e_log | benchs_math | 1 | 100.00% | 22/22/22 | 0.009650 | 0.007430 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_log/foo.c` | ok |
| gsl_cdf_gamma_P | new_benchs_expanded | 3 | 100.00% | 20/20/20 | 0.013090 | 0.010779 | 1 | 1 | gsl_cdf_gamma_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_gamma_P/foo.c` | ok |
| gsl_sf_exp_int_E1 | new_benchs_expanded | 1 | 100.00% | 16/16/16 | 0.016010 | 0.010070 | 1 | 1 | gsl_sf_exp_int_E1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_exp_int_E1/foo.c` | ok |
| safety_interlock_ctrl | new_benchs_expanded | 9 | 100.00% | 48/48/48 | 0.017202 | 0.006902 | 1 | 1 | interlock_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/safety_interlock_ctrl/foo.c` | ok |
| fdlibm53_e_atan2 | benchs_math | 2 | 100.00% | 26/26/26 | 0.012896 | 0.003092 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_atan2/foo.c` | ok |
| battery_state_estimator | new_benchs_balanced | 6 | 100.00% | 29/29/30 | 0.011730 | 0.004164 | 1 | 1 | battery_state_estimator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/battery_state_estimator/foo.c` | ok |
| env_alert_engine | new_benchs_expanded | 6 | 100.00% | 29/29/30 | 0.014636 | 0.006048 | 1 | 1 | env_alert_engine_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/env_alert_engine/foo.c` | ok |
| motor_profile | new_benchs_expanded | 7 | 100.00% | 28/28/28 | 0.012513 | 0.004684 | 1 | 1 | motor_profile_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/motor_profile/foo.c` | ok |
| obstacle_avoidance_nav | new_benchs_expanded | 8 | 100.00% | 26/26/26 | 0.010743 | 0.004208 | 1 | 1 | obstacle_avoidance_nav_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/obstacle_avoidance_nav/foo.c` | ok |
| fdlibm53_k_tan | fdlibm53_expanded | 3 | 100.00% | 15/15/16 | 0.012012 | 0.003365 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_tan/foo.c` | ok |
| supply_chain_optimizer | new_benchs_expanded | 6 | 100.00% | 22/22/22 | 0.011815 | 0.001967 | 1 | 1 | supply_chain_optimizer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/supply_chain_optimizer/foo.c` | ok |
| fdlibm53_s_ceil | fdlibm53_expanded | 1 | 100.00% | 27/27/30 | 0.012365 | 0.002726 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_ceil/foo.c` | ok |
| fdlibm53_s_rint | fdlibm53_expanded | 1 | 100.00% | 20/20/20 | 0.008473 | 0.002497 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint/foo.c` | ok |
| gsl_cdf_beta | new_benchs_expanded | 3 | 100.00% | 18/18/18 | 0.009463 | 0.002380 | 1 | 1 | gsl_cdf_beta_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_beta/foo.c` | ok |
| fdlibm53_s_rint_DB | fdlibm53_expanded | 1 | 100.00% | 20/20/20 | 0.011323 | 0.002992 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint_DB/foo.c` | ok |
| ai_decision | new_benchs_expanded | 4 | 100.00% | 18/18/18 | 0.009866 | 0.002325 | 1 | 1 | ai_decide_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/ai_decision/foo.c` | ok |
| fdlibm53_s_floor | fdlibm53_expanded | 1 | 100.00% | 27/27/30 | 0.011574 | 0.002792 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_floor/foo.c` | ok |
| fdlibm53_e_asin | fdlibm53_expanded | 1 | 100.00% | 13/13/14 | 0.011679 | 0.002810 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_asin/foo.c` | ok |
| sensor_fusion | new_benchs_balanced | 7 | 100.00% | 14/14/14 | 0.008673 | 0.001993 | 1 | 1 | sensor_fusion_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/sensor_fusion/foo.c` | ok |
| fdlibm53_s_expm1 | fdlibm53_expanded | 1 | 100.00% | 41/41/42 | 0.013277 | 0.003306 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_expm1/foo.c` | ok |
| pid_controller | new_benchs_balanced | 13 | 100.00% | 12/12/12 | 0.008938 | 0.001797 | 1 | 1 | PID_update_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/pid_controller/foo.c` | ok |
| fdlibm53_e_hypot | benchs_math | 2 | 100.00% | 22/22/22 | 0.010267 | 0.001805 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_hypot/foo.c` | ok |
| gsl_sf_ellint_RC | new_benchs_expanded | 2 | 100.00% | 34/34/34 | 0.012995 | 0.002172 | 1 | 1 | gsl_sf_ellint_RC_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_ellint_RC/foo.c` | ok |
| audio_eq_processor | new_benchs_expanded | 8 | 100.00% | 26/26/26 | 0.010126 | 0.001915 | 1 | 1 | audio_eq_processor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/audio_eq_processor/foo.c` | ok |
| bldc_commutator | new_benchs_expanded | 6 | 100.00% | 32/32/32 | 0.012848 | 0.002445 | 1 | 1 | bldc_commutator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/bldc_commutator/foo.c` | ok |
| igam | new_benchs_expanded | 2 | 95.83% | 23/24/24 | 0.013581 | 0.003063 | 1 | 1 | igamc_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/igam/foo.c` | ok |
| gsl_sf_hyperg_1F1 | new_benchs_expanded | 3 | 100.00% | 24/24/24 | 0.008728 | 0.001791 | 1 | 1 | gsl_sf_hyperg_1F1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_hyperg_1F1/foo.c` | ok |
| fdlibm53_s_ilogb | fdlibm53_expanded | 1 | 100.00% | 12/12/12 | 0.007984 | 0.001784 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_ilogb/foo.c` | ok |
| fdlibm53_s_log1p | benchs_math | 1 | 91.67% | 33/36/36 | 0.012845 | 0.002418 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_log1p/foo.c` | ok |
| gsl_cdf_fdist | new_benchs_expanded | 3 | 100.00% | 16/16/16 | 0.008923 | 0.001875 | 1 | 1 | beta_inc_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_fdist/foo.c` | ok |
| fdlibm53_e_j0 | fdlibm53_expanded | 1 | 100.00% | 17/17/18 | 0.011141 | 0.002299 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_j0/foo.c` | ok |
| fdlibm53_s_tanh | fdlibm53_expanded | 1 | 100.00% | 12/12/12 | 0.007907 | 0.001694 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_tanh/foo.c` | ok |
| collision_resolver | new_benchs_expanded | 12 | 100.00% | 8/8/8 | 0.007188 | 0.001724 | 1 | 1 | collision_resolver_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/collision_resolver/foo.c` | ok |
| fdlibm53_k_cos | fdlibm53_expanded | 2 | 100.00% | 7/7/8 | 0.010149 | 0.002275 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_cos/foo.c` | ok |
| expml | new_benchs_expanded | 1 | 100.00% | 21/21/22 | 0.014165 | 0.002568 | 1 | 1 | expm1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/expml/foo.c` | ok |
| fdlibm53_e_atanh | fdlibm53_expanded | 1 | 100.00% | 11/11/12 | 0.010864 | 0.002693 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_atanh/foo.c` | ok |
| trajectory_validator | new_benchs_balanced | 7 | 100.00% | 28/28/28 | 0.011035 | 0.001824 | 1 | 1 | trajectory_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/trajectory_validator/foo.c` | ok |
| fdlibm53_s_atan | benchs_math | 1 | 96.15% | 25/26/26 | 0.012459 | 0.002863 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_atan/foo.c` | ok |
| order_matcher | new_benchs_balanced | 7 | 100.00% | 24/24/24 | 0.009312 | 0.001854 | 1 | 1 | order_matcher_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/order_matcher/foo.c` | ok |
| fdlibm53_e_acos | benchs_math | 1 | 100.00% | 12/12/12 | 0.009095 | 0.001969 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_acos/foo.c` | ok |
| gsl_sf_lambert_W0 | new_benchs_expanded | 1 | 100.00% | 12/12/12 | 0.014792 | 0.001717 | 1 | 1 | gsl_sf_lambert_W0_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_lambert_W0/foo.c` | ok |
| iir_filter | new_benchs_balanced | 13 | 100.00% | 10/10/10 | 0.008537 | 0.001761 | 1 | 1 | iir_filter_step_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/iir_filter/foo.c` | ok |
| fdlibm53_k_sin | fdlibm53_expanded | 3 | 100.00% | 5/5/6 | 0.013585 | 0.001745 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_sin/foo.c` | ok |
| fdlibm53_e_exp | benchs_math | 1 | 95.83% | 23/24/24 | 0.013216 | 0.003013 | 1 | 1 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_exp/foo.c` | ok |
