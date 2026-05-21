# Selected Benchmark Limit Times with Default Seed 42

## Scope
- Benchmark set: expanded selected benchmark set from the latest time-sensitive analysis run
- Benchmark count: 71
- Default runtime assumptions used for interpretation:
  - `--base-seed=42`
  - `--process-count` uses the program default
  - per-benchmark `--target-coverage-ratio` is set to that benchmark's discovered coverage-limit ratio
- Reporting rule:
  - `effective_horizon_seconds` = the time when the last effective input reached the selected coverage limit
  - `total_runtime_seconds` = full summary time
  - `post_coverage_tail_seconds` = `total_runtime_seconds - effective_horizon_seconds`

## High-Level Notes
- All selected benchmarks reached their chosen coverage limit before `1.0s`; the slowest `effective_horizon_seconds` is `0.598391s`.
- Benchmarks with `effective_horizon_seconds > 0.5s`: 1
- Benchmarks with `effective_horizon_seconds > 0.1s`: 2
- Benchmarks whose post-coverage tail exceeds 50% of total runtime: 38
- This document is for clear timing reference. It should not be used as a direct overfitting target for generator design.

## By Benchmark

| Benchmark | Category | Params | Limit / Full | Target Ratio | Reached Limit Time (s) | Total Runtime (s) | Tail (s) | Tail Share | Function | Source |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|
| nmea_sentence_validator | new_benchs_expanded | 8 | 34/38 | 0.894737 | 0.598391 | 0.628533 | 0.030142 | 0.048 | nmea_sentence_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/nmea_sentence_validator/foo.c` |
| protocol_parser | new_benchs_balanced | 6 | 39/40 | 0.975000 | 0.190603 | 0.191317 | 0.000714 | 0.004 | protocol_parser_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/protocol_parser/foo.c` |
| pow | fixed | 2 | 110/114 | 0.964912 | 0.090054 | 0.090276 | 0.000222 | 0.002 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_pow/foo.c` |
| fdlibm53_s_nextafter | benchs_math | 2 | 42/44 | 0.954545 | 0.033968 | 0.034561 | 0.000593 | 0.017 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_nextafter/foo.c` |
| weak_irregular_combo | fixed | 4 | 45/46 | 0.978261 | 0.028779 | 0.043917 | 0.015138 | 0.345 | weak_irregular_combo_local | `/home/wuyunxiang/tmp/inputgen-study/benchmarks/weak_irregular_combo/foo.c` |
| fmod | fixed | 2 | 59/60 | 0.983333 | 0.019013 | 0.024998 | 0.005985 | 0.239 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_fmod/foo.c` |
| advanced_battery_mgmt | new_benchs_expanded | 10 | 39/40 | 0.975000 | 0.018645 | 0.018680 | 0.000035 | 0.002 | bms_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_battery_mgmt/foo.c` |
| smart_grid_load_balancer | new_benchs_expanded | 9 | 38/38 | 1.000000 | 0.015777 | 0.015864 | 0.000087 | 0.005 | grid_balancer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_grid_load_balancer/foo.c` |
| smart_thermostat_ctrl | new_benchs_expanded | 9 | 38/38 | 1.000000 | 0.014773 | 0.015296 | 0.000523 | 0.034 | thermostat_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/smart_thermostat_ctrl/foo.c` |
| engine_control_unit | new_benchs_expanded | 9 | 38/38 | 1.000000 | 0.014633 | 0.015689 | 0.001056 | 0.067 | ecu_control_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/engine_control_unit/foo.c` |
| industrial_plc_monitor | new_benchs_expanded | 9 | 50/50 | 1.000000 | 0.014033 | 0.014199 | 0.000166 | 0.012 | plc_monitor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_plc_monitor/foo.c` |
| autonomous_nav_planner | new_benchs_expanded | 9 | 36/36 | 1.000000 | 0.013811 | 0.013927 | 0.000116 | 0.008 | nav_planner_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/autonomous_nav_planner/foo.c` |
| http_request_router | new_benchs_balanced | 6 | 34/34 | 1.000000 | 0.013658 | 0.013795 | 0.000137 | 0.010 | http_request_router_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/http_request_router/foo.c` |
| packet_classifier | new_benchs_balanced | 8 | 58/58 | 1.000000 | 0.013498 | 0.014150 | 0.000652 | 0.046 | packet_classifier_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/packet_classifier/foo.c` |
| fdlibm53_e_sqrt | benchs_math | 1 | 42/46 | 0.913043 | 0.013429 | 0.014515 | 0.001086 | 0.075 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_sqrt/foo.c` |
| industrial_robot_interpolator | new_benchs_expanded | 9 | 38/38 | 1.000000 | 0.013045 | 0.013114 | 0.000069 | 0.005 | robot_interp_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/industrial_robot_interpolator/foo.c` |
| advanced_motion_ctrl | new_benchs_expanded | 9 | 28/28 | 1.000000 | 0.013029 | 0.013056 | 0.000027 | 0.002 | motion_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_motion_ctrl/foo.c` |
| path_evaluator | new_benchs_expanded | 6 | 28/28 | 1.000000 | 0.012998 | 0.013045 | 0.000047 | 0.004 | path_evaluator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/path_evaluator/foo.c` |
| risk_assessment | new_benchs_balanced | 6 | 30/32 | 0.937500 | 0.012848 | 0.012896 | 0.000048 | 0.004 | risk_assessment_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/risk_assessment/foo.c` |
| log_filter | fixed | 6 | 44/44 | 1.000000 | 0.012481 | 0.012831 | 0.000350 | 0.027 | log_filter_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/log_filter/foo.c` |
| csv_field_validator | new_benchs_expanded | 6 | 40/40 | 1.000000 | 0.012051 | 0.012708 | 0.000657 | 0.052 | csv_field_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/csv_field_validator/foo.c` |
| traffic_light_ctrl | new_benchs_expanded | 6 | 40/40 | 1.000000 | 0.011098 | 0.011585 | 0.000487 | 0.042 | traffic_light_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/traffic_light_ctrl/foo.c` |
| hysteresis_ctrl | new_benchs_expanded | 6 | 24/24 | 1.000000 | 0.011095 | 0.011219 | 0.000124 | 0.011 | hysteresis_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/hysteresis_ctrl/foo.c` |
| advanced_task_scheduler | new_benchs_expanded | 8 | 42/42 | 1.000000 | 0.010889 | 0.011189 | 0.000300 | 0.027 | task_scheduler_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/advanced_task_scheduler/foo.c` |
| fdlibm53_s_scalbn | benchs_math | 2 | 16/16 | 1.000000 | 0.010833 | 0.012416 | 0.001583 | 0.127 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_scalbn/foo.c` |
| fdlibm53_e_log | benchs_math | 1 | 22/22 | 1.000000 | 0.010155 | 0.010274 | 0.000119 | 0.012 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_log/foo.c` |
| gsl_cdf_gamma_P | new_benchs_expanded | 3 | 20/20 | 1.000000 | 0.009351 | 0.009411 | 0.000060 | 0.006 | gsl_cdf_gamma_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_gamma_P/foo.c` |
| gsl_sf_exp_int_E1 | new_benchs_expanded | 1 | 16/16 | 1.000000 | 0.007364 | 0.007660 | 0.000296 | 0.039 | gsl_sf_exp_int_E1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_exp_int_E1/foo.c` |
| safety_interlock_ctrl | new_benchs_expanded | 9 | 48/48 | 1.000000 | 0.006765 | 0.009937 | 0.003172 | 0.319 | interlock_ctrl_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/safety_interlock_ctrl/foo.c` |
| fdlibm53_e_atan2 | benchs_math | 2 | 26/26 | 1.000000 | 0.005564 | 0.010348 | 0.004784 | 0.462 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_atan2/foo.c` |
| battery_state_estimator | new_benchs_balanced | 6 | 29/30 | 0.966667 | 0.004838 | 0.008545 | 0.003707 | 0.434 | battery_state_estimator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/battery_state_estimator/foo.c` |
| env_alert_engine | new_benchs_expanded | 6 | 29/30 | 0.966667 | 0.004588 | 0.010088 | 0.005500 | 0.545 | env_alert_engine_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/env_alert_engine/foo.c` |
| motor_profile | new_benchs_expanded | 7 | 28/28 | 1.000000 | 0.003954 | 0.007987 | 0.004033 | 0.505 | motor_profile_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/motor_profile/foo.c` |
| obstacle_avoidance_nav | new_benchs_expanded | 8 | 26/26 | 1.000000 | 0.003947 | 0.008190 | 0.004243 | 0.518 | obstacle_avoidance_nav_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/obstacle_avoidance_nav/foo.c` |
| fdlibm53_k_tan | fdlibm53_expanded | 3 | 15/16 | 0.937500 | 0.003939 | 0.007514 | 0.003575 | 0.476 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_tan/foo.c` |
| supply_chain_optimizer | new_benchs_expanded | 6 | 22/22 | 1.000000 | 0.003638 | 0.007428 | 0.003790 | 0.510 | supply_chain_optimizer_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/supply_chain_optimizer/foo.c` |
| fdlibm53_s_ceil | fdlibm53_expanded | 1 | 27/30 | 0.900000 | 0.003504 | 0.007105 | 0.003601 | 0.507 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_ceil/foo.c` |
| fdlibm53_s_rint | fdlibm53_expanded | 1 | 20/20 | 1.000000 | 0.003400 | 0.007464 | 0.004064 | 0.544 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint/foo.c` |
| gsl_cdf_beta | new_benchs_expanded | 3 | 18/18 | 1.000000 | 0.003399 | 0.006663 | 0.003264 | 0.490 | gsl_cdf_beta_P_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_beta/foo.c` |
| smooth_eq_combo | fixed | 2 | 34/34 | 1.000000 | 0.003310 | 0.008454 | 0.005144 | 0.608 | smooth_eq_combo_local | `/home/wuyunxiang/tmp/inputgen-study/benchmarks/smooth_eq_combo/foo.c` |
| fdlibm53_s_rint_DB | fdlibm53_expanded | 1 | 20/20 | 1.000000 | 0.003246 | 0.007148 | 0.003902 | 0.546 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_rint_DB/foo.c` |
| ai_decision | new_benchs_expanded | 4 | 18/18 | 1.000000 | 0.002707 | 0.007074 | 0.004367 | 0.617 | ai_decide_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/ai_decision/foo.c` |
| fdlibm53_s_floor | fdlibm53_expanded | 1 | 27/30 | 0.900000 | 0.002693 | 0.006789 | 0.004096 | 0.603 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_floor/foo.c` |
| fdlibm53_e_asin | fdlibm53_expanded | 1 | 13/14 | 0.928571 | 0.002690 | 0.007358 | 0.004668 | 0.634 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_asin/foo.c` |
| sensor_fusion | new_benchs_balanced | 7 | 14/14 | 1.000000 | 0.002656 | 0.007119 | 0.004463 | 0.627 | sensor_fusion_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/sensor_fusion/foo.c` |
| fdlibm53_s_expm1 | fdlibm53_expanded | 1 | 41/42 | 0.976190 | 0.002608 | 0.008735 | 0.006127 | 0.701 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_expm1/foo.c` |
| pid_controller | new_benchs_balanced | 13 | 12/12 | 1.000000 | 0.002604 | 0.007376 | 0.004772 | 0.647 | PID_update_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/pid_controller/foo.c` |
| fdlibm53_e_hypot | benchs_math | 2 | 22/22 | 1.000000 | 0.002562 | 0.008467 | 0.005905 | 0.697 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_hypot/foo.c` |
| gsl_sf_ellint_RC | new_benchs_expanded | 2 | 34/34 | 1.000000 | 0.002531 | 0.007140 | 0.004609 | 0.645 | gsl_sf_ellint_RC_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_ellint_RC/foo.c` |
| piecewise_combo | fixed | 6 | 46/46 | 1.000000 | 0.002510 | 0.013404 | 0.010894 | 0.813 | piecewise_combo_local | `/home/wuyunxiang/tmp/inputgen-study/benchmarks/piecewise_combo/foo.c` |
| audio_eq_processor | new_benchs_expanded | 8 | 26/26 | 1.000000 | 0.002490 | 0.010179 | 0.007689 | 0.755 | audio_eq_processor_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/audio_eq_processor/foo.c` |
| bldc_commutator | new_benchs_expanded | 6 | 32/32 | 1.000000 | 0.002438 | 0.006999 | 0.004561 | 0.652 | bldc_commutator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/bldc_commutator/foo.c` |
| igam | new_benchs_expanded | 2 | 23/24 | 0.958333 | 0.002384 | 0.007056 | 0.004672 | 0.662 | igamc_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/igam/foo.c` |
| gsl_sf_hyperg_1F1 | new_benchs_expanded | 3 | 24/24 | 1.000000 | 0.002317 | 0.006931 | 0.004614 | 0.666 | gsl_sf_hyperg_1F1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_hyperg_1F1/foo.c` |
| fdlibm53_s_ilogb | fdlibm53_expanded | 1 | 12/12 | 1.000000 | 0.002234 | 0.007075 | 0.004841 | 0.684 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_ilogb/foo.c` |
| fdlibm53_s_log1p | benchs_math | 1 | 33/36 | 0.916667 | 0.002207 | 0.008793 | 0.006586 | 0.749 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_log1p/foo.c` |
| gsl_cdf_fdist | new_benchs_expanded | 3 | 16/16 | 1.000000 | 0.002177 | 0.006597 | 0.004420 | 0.670 | beta_inc_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_cdf_fdist/foo.c` |
| fdlibm53_e_j0 | fdlibm53_expanded | 1 | 17/18 | 0.944444 | 0.002171 | 0.008843 | 0.006672 | 0.755 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_j0/foo.c` |
| fdlibm53_s_tanh | fdlibm53_expanded | 1 | 12/12 | 1.000000 | 0.002165 | 0.006325 | 0.004160 | 0.658 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_tanh/foo.c` |
| collision_resolver | new_benchs_expanded | 12 | 8/8 | 1.000000 | 0.002125 | 0.008398 | 0.006273 | 0.747 | collision_resolver_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/collision_resolver/foo.c` |
| fdlibm53_k_cos | fdlibm53_expanded | 2 | 7/8 | 0.875000 | 0.002075 | 0.005658 | 0.003583 | 0.633 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_cos/foo.c` |
| expml | new_benchs_expanded | 1 | 21/22 | 0.954545 | 0.002064 | 0.007444 | 0.005380 | 0.723 | expm1_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/expml/foo.c` |
| fdlibm53_e_atanh | fdlibm53_expanded | 1 | 11/12 | 0.916667 | 0.002034 | 0.006858 | 0.004824 | 0.703 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_atanh/foo.c` |
| trajectory_validator | new_benchs_balanced | 7 | 28/28 | 1.000000 | 0.002032 | 0.007298 | 0.005266 | 0.722 | trajectory_validator_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/trajectory_validator/foo.c` |
| fdlibm53_s_atan | benchs_math | 1 | 25/26 | 0.961538 | 0.002023 | 0.007170 | 0.005147 | 0.718 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_s_atan/foo.c` |
| order_matcher | new_benchs_balanced | 7 | 24/24 | 1.000000 | 0.002023 | 0.006851 | 0.004828 | 0.705 | order_matcher_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/order_matcher/foo.c` |
| fdlibm53_e_acos | benchs_math | 1 | 12/12 | 1.000000 | 0.002013 | 0.008309 | 0.006296 | 0.758 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_acos/foo.c` |
| gsl_sf_lambert_W0 | new_benchs_expanded | 1 | 12/12 | 1.000000 | 0.002005 | 0.008598 | 0.006593 | 0.767 | gsl_sf_lambert_W0_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/gsl_sf_lambert_W0/foo.c` |
| iir_filter | new_benchs_balanced | 13 | 10/10 | 1.000000 | 0.002000 | 0.007709 | 0.005709 | 0.741 | iir_filter_step_local | `/home/wuyunxiang/cover-allocate-select/new_benchs/iir_filter/foo.c` |
| fdlibm53_k_sin | fdlibm53_expanded | 3 | 5/6 | 0.833333 | 0.001958 | 0.007089 | 0.005131 | 0.724 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_k_sin/foo.c` |
| fdlibm53_e_exp | benchs_math | 1 | 23/24 | 0.958333 | 0.001950 | 0.006803 | 0.004853 | 0.713 | foo_raw | `/home/wuyunxiang/cover-allocate-select/benchs/fdlibm53_e_exp/foo.c` |

## By Parameter Count

| Params | Benchmark Count | Slowest Reached Limit Time (s) | Median Reached Limit Time (s) | Mean Reached Limit Time (s) |
|---:|---:|---:|---:|---:|
| 1 | 19 | 0.013429 | 0.002234 | 0.003682 |
| 2 | 10 | 0.090054 | 0.004437 | 0.017229 |
| 3 | 6 | 0.009351 | 0.002858 | 0.003857 |
| 4 | 2 | 0.028779 | 0.015743 | 0.015743 |
| 6 | 13 | 0.190603 | 0.011098 | 0.022680 |
| 7 | 4 | 0.003954 | 0.002344 | 0.002666 |
| 8 | 5 | 0.598391 | 0.010889 | 0.125843 |
| 9 | 8 | 0.015777 | 0.013922 | 0.013233 |
| 10 | 1 | 0.018645 | 0.018645 | 0.018645 |
| 12 | 1 | 0.002125 | 0.002125 | 0.002125 |
| 13 | 2 | 0.002604 | 0.002302 | 0.002302 |
