# cover-allocate-select

一个面向**数值型标量函数分支覆盖**的多进程搜索工具。  
它通过三类任务协同工作：

- 任务 1：随机生成输入并为每个未覆盖目标维护候选初始输入队列
- 任务 2：从候选队列中选目标，调用 optimizer 做定向优化
- 任务 3：保留一部分纯探索预算，随机选目标直接优化

底层使用 LLVM pass 对目标函数插桩，运行时通过共享内存同步覆盖信息、候选分数和调度计划。

---

## 先看这里

### 1. 一次完整运行怎么做

#### 步骤 1：指定目标函数

仓库根目录的 [target_input.txt](/home/wuyunxiang/cover-allocate-select/target_input.txt) 必须有两行：

1. **待测源文件的绝对路径**
2. **待测函数名**

例如，如果要跑 `pow` benchmark，在仓库根目录执行：

```bash
cat > target_input.txt <<EOF
$(pwd)/benchs/fdlibm53_e_pow/foo.c
foo_raw
EOF
```

注意：

- 第一行必须是**绝对路径**
- `target_input.txt` 当前仓库里自带的内容可能是旧路径，**不要直接相信，先覆盖掉**

#### 步骤 2：如有需要，修改覆盖率阈值和项目总时限

编译期配置在 [include/shared/config.h](/home/wuyunxiang/cover-allocate-select/include/shared/config.h)：

```cpp
inline double g_target_coverage_ratio = 1.0;
inline std::uint64_t g_project_time_limit_ns = 1000000000ULL;
```

含义：

- `g_target_coverage_ratio`
  - 目标覆盖比例
  - 程序内部实际阈值是 `ceil(node_count * g_target_coverage_ratio)`
- `g_project_time_limit_ns`
  - 项目总时限，默认 `1s`

例如：

- `pow` 常用阈值：`110/114`
- `fmod` 常用阈值：`59/60`

#### 步骤 3：重新 configure 并构建

```bash
rm -rf build
cmake -S . -B build
cmake --build build -j
```

这里有一个很重要的约束：

> 只要你改了 `target_input.txt`，就必须重新执行 `cmake -S . -B build`。  
> 因为目标源文件路径和目标函数名是在 **configure 阶段** 读入的。

#### 步骤 4：运行

```bash
./build/bin/cover_allocate_select output/instrumentation_result.txt 1
```

参数说明：

- 第一个参数几乎总是 `output/instrumentation_result.txt`
  - 它由插桩阶段自动生成
- 第二个参数是可选的 `base_seed`
  - 不写时默认为 `1`

例如跑 10 个 seed：

```bash
for seed in $(seq 1 10); do
  ./build/bin/cover_allocate_select output/instrumentation_result.txt "$seed"
done
```

### 2. 默认运行结果怎么看

这一点要先说清楚：

> **当前主仓库默认二进制在成功路径上不会打印完整项目级 summary。**

也就是说：

- `exit code = 0`
  - 只表示程序**正常结束**
  - **不等于**已经达到目标覆盖率
- [output/instrumentation_result.txt](/home/wuyunxiang/cover-allocate-select/output/instrumentation_result.txt)
  - 是插桩元数据
  - **不是**最终覆盖率报告

所以当前仓库的默认运行更适合做：

- 功能验证
- 崩溃检查
- 算法行为调试

如果你要做像“达到某个覆盖率阈值用了多久”“最终每进程平均跑了多少轮”这样的**正式对比评测**，我们目前的做法是：

- 复制一个临时评测副本
- 在副本里加最小 summary 埋点
- 不污染主仓库运行内核

本文档前面的结果说明，就是按这套方式得到的。

### 3. 当前已经拿到的关键结果

以下结果是 **2026-05-14 本地评测**，对比对象是：

- 基线：git `HEAD` 提交 `fce505a857834c04f63354bba5937914f91b05b2`
- 当前实现：包含“本地 covered-node mirror 修复”的当前工作树

评测口径：

- `pow` 阈值：`110/114 = 0.9649122807017544`
- `fmod` 阈值：`59/60 = 0.9833333333333333`
- 项目总时限：`1s`
- 每个 benchmark：`10` 个 seed
- 指标：**首次达到阈值的时间**

这里的“阈值到达时间”不是 full coverage time，而是：

> 第一次满足 `covered_all_count >= target_covered_node_count` 的时间

#### 当前实现 vs HEAD

| benchmark | 阈值 | HEAD 平均到达时间 | 当前实现平均到达时间 | 加速比 |
|---|---:|---:|---:|---:|
| `pow` | `110/114` | `0.569080 s` | `0.176079 s` | `3.23x` |
| `fmod` | `59/60` | `0.172584 s` | `0.129865 s` | `1.33x` |

中位数结果：

| benchmark | HEAD 中位数 | 当前实现中位数 | 加速比 |
|---|---:|---:|---:|
| `pow` | `0.647016 s` | `0.188804 s` | `3.43x` |
| `fmod` | `0.177047 s` | `0.136445 s` | `1.30x` |

解释：

- `pow`
  - 当前实现比 `HEAD` 明显更快
  - 达到 `96.xx%` 阈值的时间大约缩短到原来的 `31%`
- `fmod`
  - 当前实现也更快
  - 达到 `98.xx%` 阈值的时间大约缩短到原来的 `75%`

如果你要追这组结果对应的详细 per-seed 对照，我本地保存的是一份临时评测报告，不在主仓库里；主仓库 README 这里只保留核心结论。

---

## 项目定位

这个项目不是通用模糊测试器，也不是符号执行器。它更接近：

> **针对“数值型、标量参数、可插桩目标函数”的分支覆盖优化器**

它的核心假设是：

- 目标函数参数都是标量数值
- 通过 branch distance 可以构造“离目标叶子还有多远”的连续或近连续评分
- 随机生成 + 定向优化 比单纯随机更适合逼近难覆盖分支

---

## 当前算法框架

### 总体流程

一次完整运行大致分成四层：

1. **LLVM 插桩阶段**
   - 读取 `target_input.txt`
   - 对指定函数插入 `__pen(...)`
   - 生成 [output/instrumentation_result.txt](/home/wuyunxiang/cover-allocate-select/output/instrumentation_result.txt)

2. **运行时静态状态初始化**
   - 从 `instrumentation_result.txt` 重建节点树
   - 初始化：
     - 节点深度
     - 叶子列表
     - 每个叶子的祖先路径
     - 每个节点对应的未覆盖叶子集合

3. **多进程搜索阶段**
   - 主进程：`allocation_experiment_process`
   - 工作进程：`worker_process`
   - 进程间通过共享内存同步：
     - 全局覆盖状态
     - 任务 1 收集阶段的共享分数
     - target history
     - allocation plan

4. **三任务协同阶段**
   - 任务 1：`generate_evaluate_task`
   - 任务 2：`guided_iterate_task`
   - 任务 3：`self_iterate_task`

### 任务 1：Generate / Evaluate

任务 1 做的事情是：

- 随机生成输入
- 执行目标函数
- 根据 branch distance 给未覆盖叶子打分
- 为每个未覆盖叶子维护自己的候选初始输入优先队列

设计重点：

- 不是一个全局大队列，而是**每个未覆盖叶子一个小顶堆**
- 输入值统一保存在共享输入池中
- 队列元素只保存：
  - `score`
  - `input_slot`

任务 1 有明确阶段：

- `collecting_shared_scores`
- `shared_collection_finished_pending_rebuild`
- `collection_ready`

收集阶段先攒分数分布，之后再基于共享排序结果给各叶子计算阈值并 compact。

### 任务 2：Guided Iterate

任务 2 从任务 1 的候选池中选择：

- 一个目标叶子
- 该目标当前最好的初始输入

然后调用 optimizer 做定向优化。

目标选择逻辑在：

- [decision_selector.cpp](/home/wuyunxiang/cover-allocate-select/src/task/guided_iterate/decision_selector.cpp)

它综合考虑：

- 当前 top1 分数
- 历史 progress ratio
- failure count

在 experiment mode 之前，它保留一部分随机选择；进入 experiment mode 之后，更多依赖 selector。

### 任务 3：Self Iterate

任务 3 是保底探索分支：

- 直接随机生成一个输入
- 随机选一个当前未覆盖叶子
- 直接调用 optimizer

它的作用不是替代任务 2，而是避免系统过度依赖任务 1 队列和当前 selector。

### Optimizer

当前默认 optimizer 在：

- [optimizer.cpp](/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/optimizer.cpp)
- [basinhopping.cpp](/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/kernel/basinhopping.cpp)
- [powell.cpp](/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/kernel/powell.cpp)

默认参数在：

- [options.h](/home/wuyunxiang/cover-allocate-select/include/process/components/optimizer/kernel/options.h)

默认值：

- `basinhopping_niter = 2`
- `basinhopping_stepsize = 300.0`
- `powell_xtol = 1e-12`
- `powell_ftol = 1e-12`
- `powell_maxiter = parameter_count * 1000`

---

## 仓库结构

### 核心目录

- [include/](/home/wuyunxiang/cover-allocate-select/include)
  - 头文件
- [src/](/home/wuyunxiang/cover-allocate-select/src)
  - 核心实现
- [benchs/](/home/wuyunxiang/cover-allocate-select/benchs)
  - 传统 benchmark
- [new_benchs/](/home/wuyunxiang/cover-allocate-select/new_benchs)
  - 新增 benchmark
- [tests/](/home/wuyunxiang/cover-allocate-select/tests)
  - 小测试目标
- [output/](/home/wuyunxiang/cover-allocate-select/output)
  - 插桩输出元数据

### 重点文件

- [CMakeLists.txt](/home/wuyunxiang/cover-allocate-select/CMakeLists.txt)
  - 构建入口
- [target_input.txt](/home/wuyunxiang/cover-allocate-select/target_input.txt)
  - 当前待测目标
- [include/shared/config.h](/home/wuyunxiang/cover-allocate-select/include/shared/config.h)
  - 编译期覆盖率阈值和总时限
- [src/main.cpp](/home/wuyunxiang/cover-allocate-select/src/main.cpp)
  - 多进程入口
- [src/instrumentation/insert_module/insert_cover_pass.cpp](/home/wuyunxiang/cover-allocate-select/src/instrumentation/insert_module/insert_cover_pass.cpp)
  - LLVM pass
- [src/instrumentation/insert_module/pen_runtime.cpp](/home/wuyunxiang/cover-allocate-select/src/instrumentation/insert_module/pen_runtime.cpp)
  - branch distance runtime

---

## 构建和运行环境要求

### 系统要求

- Linux
- 支持 `fork()`、`mmap(MAP_SHARED|MAP_ANONYMOUS)`、`pthread_rwlock`

当前代码明显依赖 POSIX 多进程和共享内存，不是 Windows 工程。

### 工具链要求

- `cmake >= 3.16`
- `clang`
- `opt`
- `llvm-config`
- `LLVM >= 18`

[CMakeLists.txt](/home/wuyunxiang/cover-allocate-select/CMakeLists.txt) 会直接检查 LLVM 版本，低于 18 会失败。

---

## 支持的目标函数形式

这个约束非常重要，来自插桩 pass 的显式检查：

- 不支持可变参数函数
- 不支持指针参数
- 不支持数组参数
- 不支持结构体/聚合参数
- 不支持向量参数
- 不支持函数参数
- 只支持：
  - 整数标量
  - `float`
  - `double`

对应实现见：

- [insert_cover_pass.cpp](/home/wuyunxiang/cover-allocate-select/src/instrumentation/insert_module/insert_cover_pass.cpp)

参数在 runtime 里统一以 `double*` 形式传入包装入口 `__function_under_cover_entry(...)`，再转换回目标函数原始参数类型。

---

## 推荐运行方式

### A. 只想验证“当前目标能不能正常跑”

这是最短路径：

```bash
cat > target_input.txt <<EOF
$(pwd)/benchs/fdlibm53_e_pow/foo.c
foo_raw
EOF

rm -rf build
cmake -S . -B build
cmake --build build -j

./build/bin/cover_allocate_select output/instrumentation_result.txt 1
echo $?
```

解释：

- `0` 说明程序正常结束
- 但不代表已经达到 full coverage

### B. 想做 `pow` / `fmod` 这种阈值实验

#### `pow`

把 [include/shared/config.h](/home/wuyunxiang/cover-allocate-select/include/shared/config.h) 改成：

```cpp
#pragma once

#include <cstdint>

inline double g_target_coverage_ratio = 110.0 / 114.0;
inline std::uint64_t g_project_time_limit_ns = 1000000000ULL;
```

把 [target_input.txt](/home/wuyunxiang/cover-allocate-select/target_input.txt) 改成：

```text
<repo-absolute-path>/benchs/fdlibm53_e_pow/foo.c
foo_raw
```

然后重新构建并运行：

```bash
rm -rf build
cmake -S . -B build
cmake --build build -j

for seed in $(seq 1 10); do
  ./build/bin/cover_allocate_select output/instrumentation_result.txt "$seed"
done
```

#### `fmod`

把 [include/shared/config.h](/home/wuyunxiang/cover-allocate-select/include/shared/config.h) 改成：

```cpp
#pragma once

#include <cstdint>

inline double g_target_coverage_ratio = 59.0 / 60.0;
inline std::uint64_t g_project_time_limit_ns = 1000000000ULL;
```

把 [target_input.txt](/home/wuyunxiang/cover-allocate-select/target_input.txt) 改成：

```text
<repo-absolute-path>/benchs/fdlibm53_e_fmod/foo.c
foo_raw
```

然后重新构建并运行同样的 10-seed 命令。

### C. 跑完后恢复默认配置

如果想回到默认 full-ratio / 1s 配置，把 [include/shared/config.h](/home/wuyunxiang/cover-allocate-select/include/shared/config.h) 恢复成：

```cpp
#pragma once

#include <cstdint>

inline double g_target_coverage_ratio = 1.0;
inline std::uint64_t g_project_time_limit_ns = 1000000000ULL;
```

---

## 当前实现里值得知道的设计点

### 1. 进程数不是命令行参数

当前总进程数由：

- `std::thread::hardware_concurrency()`

自动决定，至少是 `2`。

对应实现：

- [src/main.cpp](/home/wuyunxiang/cover-allocate-select/src/main.cpp)

### 2. build 阶段就会插桩

`cmake --build build` 不只是编译 C++ 源码，还会：

- 编译目标 C 源文件为 bitcode
- 跑 LLVM pass
- 生成 instrumented bitcode / object
- 生成 `output/instrumentation_result.txt`

所以：

> 这个项目的 build 不是“单纯编译仓库自身”，而是“编译仓库 + 编译并插桩当前目标函数”。

### 3. 当前主仓库没有正式批量评测框架

这是有意保留的现状：

- 主仓库聚焦算法本体
- 正式的项目级/optimizer 级对比，当前主要通过临时评测副本做

因此：

- README 里会写清楚我们已经测到的结果
- 但不会把所有临时评测脚本一起塞回主仓库

---

## 已知限制

- 成功运行时默认没有完整 summary 输出
- `target_input.txt` 走的是 configure-time 配置，不是 runtime 配置
- 目标函数参数类型限制比较强
- 进程数当前不是显式可配置项
- 许多实验用指标目前仍依赖临时评测副本，而不是主仓库内建命令

---

## 如果你只记三件事

1. **先改 `target_input.txt`，而且要写绝对路径。**
2. **改完 `target_input.txt` 后必须重新 `cmake -S . -B build`。**
3. **当前仓库默认运行成功并不自动给你覆盖率报表；正式结果对比要靠额外 summary harness。**
