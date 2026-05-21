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
- `total_runtime_seconds`

### 4.2 触发新覆盖的输入

```bash
cat output/inputs_for_coverage.txt
```

每条记录包含：

- `trigger_time_ns`
- `source`
- `new_global_covered_count`
- `input`

### 4.3 无可选目标事件

```bash
cat output/no_selectable_events.txt
```

### 4.4 插桩结果文件

```bash
cat output/instrumentation_result.txt
```
