# cover-allocate-select

## 1. 指定目标函数

在仓库根目录写入 `target_input.txt`，共两行：

1. 目标源文件**绝对路径**
2. 目标函数名

示例：

```bash
cat > target_input.txt <<EOF
$(pwd)/benchs/fdlibm53_e_pow/foo.c
foo_raw
EOF
```

如果修改了 `target_input.txt`，需要重新执行 `cmake -S . -B build`。

## 2. 构建

```bash
cmake -S . -B build
cmake --build build -j
```

可执行文件：

```bash
./build/bin/cover_allocate_select
```

## 3. 运行

基本用法：

```bash
./build/bin/cover_allocate_select \
  --base-seed 42 \
  --target-coverage-ratio 1.0 \
  --time-limit-seconds 3 \
  --process-count 8
```

可用参数：

- `--base-seed <u64>`
- `--target-coverage-ratio <double>`
- `--time-limit-seconds <double>`
- `--process-count <u32>`

最小示例：

```bash
./build/bin/cover_allocate_select --time-limit-seconds 3
```

## 4. 查看结果

程序结束后会：

1. 把 summary 打印到标准输出
2. 在 `output/` 下写出结果文件

### 4.1 覆盖摘要

```bash
cat output/coverage_run_summary.txt
```

字段：

- `reached_target`
- `covered_all_count`
- `target_covered_node_count`
- `coverage_ratio`
- `actual_business_execution_seconds`
- `max_core_execution_seconds`

### 4.2 触发新覆盖的输入

```bash
cat output/inputs_for_coverage.txt
```

每条记录包含：

- `core_execution_elapsed_ns`
- `source`
- `new_global_covered_count`
- `input`

其中：

- `actual_business_execution_seconds`
  - 是 `main` 统计的总业务执行时间
- `max_core_execution_seconds`
  - 是各进程输出中 `core_execution_elapsed_ns` 最大值的再取最大
  - 表示最晚一次产生新覆盖事件的进程时间

### 4.3 无可选目标事件

```bash
cat output/no_selectable_events.txt
```

### 4.4 插桩结果文件

```bash
cat output/instrumentation_result.txt
```

## 5. 运行 68 benchmark 评测脚本

当前仓库内置了一个长期复用的评测脚本：

```bash
python3 scripts/evaluate_runnable68_3s.py --result-dir baseline
```

它会评测当前统一口径下的 **68 个可运行 benchmark**，并自动完成：

1. 改写 `target_input.txt`
2. 重新配置并构建
3. 先用 `3s` 预算测出该 benchmark 的覆盖上限
4. 再把测得上限换成 `--target-coverage-ratio` 进行第二次运行
5. 记录：
   - `covered/theoretical/total`
   - `actual_business_execution_seconds`
   - `max_core_execution_seconds`

结果会写到：

- `output/<result-dir>/runnable68_3s_evaluation.md`
- `output/<result-dir>/runnable68_3s_evaluation.json`
- `output/<result-dir>/runnable68_3s_evaluation.state.json`

建议：

- 同一个代码版本中断后继续跑，复用同一个 `--result-dir`
- 不同优化版本做对比时，使用不同的 `--result-dir`
- 如果要在同一目录下从头重跑，显式加 `--fresh`
- `--fresh` 会立即重置脚本管理的这三个结果文件，然后从头重跑
  - 即使 `--result-dir` 和之前相同、其它参数也变化了，也不会继续沿用旧 state
  - 但它不会删除该目录下脚本不管理的其它额外文件

其中：

- `.md`
  - 适合直接阅读和后续方案对比
- `.json`
  - 适合脚本化比较
- `.state.json`
  - 用于断点续跑

支持的命令行参数：

- `--catalog <path>`
  - 指定 68 benchmark catalog JSON
- `--theoretical-overrides <path>`
  - 指定理论可覆盖数覆写 JSON
- `--result-dir <relative-path>`
  - 指定结果目录，实际写入 `output/<relative-path>/`
- `--time-limit-seconds <double>`
  - ceiling measurement 的单 benchmark 时间预算，默认 `3.0`
- `--base-seed <int>`
  - 传给程序的 `--base-seed`，默认 `42`
- `--process-count <int>`
  - 可选覆盖程序默认的 `--process-count`
- `--jobs <int>`
  - `cmake --build` 的并行编译任务数，默认 `4`
- `--benchmarks <comma-separated>`
  - 仅评测逗号分隔的 benchmark 子集
- `--ceiling-replay-attempts <int>`
  - 第二阶段 replay run 的最大重试次数，默认 `3`
- `--ceiling-measurement-attempts <int>`
  - 每个 benchmark 的 `[3s ceiling measurement + replay]` 整体最大尝试次数，默认 `3`
- `--fresh`
  - 忽略已有 state，从头开始

脚本对每个 benchmark 的固定评测配置是：

1. 写入该 benchmark 的 `source` 和 `function` 到 `target_input.txt`
2. 重新执行：
   - `cmake -S . -B build`
   - `cmake --build build -j <jobs>`
3. 第一次运行程序：
   - `--base-seed <base-seed>`
   - `--target-coverage-ratio 1.0`
   - `--time-limit-seconds <time-limit-seconds>`
   - 如果指定了 `--process-count`，则一并传入
4. 从第一次运行结果中读取：
   - `covered/theoretical/total`
   - 以及按 `covered/total` 反推的 ceiling replay ratio
5. 第二次运行程序：
   - 使用第一次反推得到的 `--target-coverage-ratio`
   - 其它参数与第一次保持一致
6. 最终记录：
   - `covered/theoretical/total`
     - 来自第一次 3s ceiling measurement
   - `actual_business_execution_seconds`
   - `max_core_execution_seconds`
     - 来自第二次 replay run

### 5.1 冒烟运行少量 benchmark

```bash
python3 scripts/evaluate_runnable68_3s.py \
  --result-dir smoke \
  --benchmarks traffic_light_ctrl,igam,pow
```

### 5.2 断点续跑

如果脚本中途被打断，直接再次运行同一命令即可续跑：

```bash
python3 scripts/evaluate_runnable68_3s.py --result-dir baseline
```

如果希望忽略已有状态、重新开始：

```bash
python3 scripts/evaluate_runnable68_3s.py --result-dir baseline --fresh
```
