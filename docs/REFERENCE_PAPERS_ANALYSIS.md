# 参考论文精选分析（8 篇）

筛选标准：CCF-A 或同级别顶级会议/期刊 + 与本项目至少 2 个核心模块直接映射。

---

## [1] StageSAT: Scalable Floating-Point Satisfiability via Staged Optimization

**刊物信息**: PLDI 2026（CCF-A 顶级 PL 会议）
**标签**: [A,B] 浮点SMT, 分阶段优化, ULP距离, basinhopping, 精度悬崖

### 1. 核心问题

现有基于优化的浮点 SMT 求解器（XSat、goSAT、Grater）受两大瓶颈制约：
- **非光滑目标函数**：不规则、非凸的能量景观导致数值搜索陷入局部极小或平坦高原
- **有限精度问题**：容差阈值产生伪 SAT（spurious SAT），步长限制丢失真实解

### 2. 核心方法

三阶段流水线：

**S1（投影辅助平方距离目标）**：对线性约束用 Moore-Penrose 伪逆做正交投影，将变量投影到约束可行空间，目标函数为投影后的平方残差 `f₁ = Σ(max(0, gᵢ(x))²)`。此阶段利用实数空间梯度信息快速下降，但不用于判定 SAT（因投影非 IEEE 754 精确）。

**S2（平方 ULP 目标）**：将目标切换为 ULP 距离的平方 `f₂ = Σ Δ_ULP(xᵢ, target)²`。`Δ_ULP` 通过 `ordered_bits` 函数将 IEEE 754 位模式映射为单调整数后取差——位级对齐浮点离散结构。SAT 判定条件：`f₂ == 0`（representing function 验证），保证 0% 伪 SAT。使用 derivative-free multi-start 全局优化。

**S3（n-ULP 格点精修）**：S2 收敛到近似解后，在浮点格点上做离散搜索。`nth_fp(N, x)` 直接对 bit 整数加法走 N 个浮点邻居——完全绕过实数梯度，在任意量级均可导航。basinhopping minimizer 驱动。

### 3. 实验结果

- **Benchmark**: SMT-COMP'25 QF_FP（MathSAT-Small 130, Middle 35, Large 49）+ JFS 111 + Grater 118 套
- **基线**: 4 个 complete solver（Z3, MathSAT5, Bitwuzla, cvc5）+ 4 个 incomplete solver（XSat, goSAT, Grater, JFS）
- **MathSAT-Large（49 实例，26 SAT 23 UNSAT）**: StageSAT 24 SAT（92.3% 召回），0% false SAT，中位 14.96s；Bitwuzla 19 SAT（73.1%），中位 170.45s → **5-10x 加速**
- **全 5 套合计 439+ 公式**: 4 套 100% SAT 召回，仅 Large 套 4 个超时
- **48 小时压力测试**: sin.c.125 StageSAT 379s 解决，Bitwuzla >48h 超时
- **消融**: 三阶段及投影、平方度量、ULP 聚合各组件均必要

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **三阶段 square→ULP→discrete 设计** → 我们的 basinhopping（square 目标 d²）→ ULP refine（位级精修）→ 重投循环完全同构
- **ULP 距离目标 d² 的梯度优势**：梯度 = 2d，线性增长不饱和——论证了我们退层目标表达式从 d/(1+d) 改为 d² 的方向
- **精度悬崖分析**：StageSAT 明确排除 NaN/Inf 且 S3 用位级格点绕过——与我们的 kernel 测试结论（1e30 处 bracket 失效、800 处仍有效）完全一致
- **ordered_bits 函数**：将 IEEE 754 位模式映射为单调 unsigned integer，ULP 距离 = 位差——可直接用于我们 ULP refine 模块的距离度量

**4.2 与本项目实现的差异**

| 维度 | StageSAT | 本项目 |
|------|------|------|
| 求解目标 | SMT 公式可满足性 | 分支覆盖率目标叶节点 |
| 深度信息 | 无（所有约束平权求和） | depth_gap（深度优先） |
| 输入空间 | 完整 IEEE 754（排除 NaN/Inf） | 12 桶采样（含 NaN/Inf） |
| 运行模式 | 离线一次性求解 | 在线迭代筛选 + 优化 |
| 初始点 | multi-start 随机 | 参数分布采样器 |

**4.3 可直接应用到的代码位置**

- `src/process/components/optimizer/ulp/ulp_refine.cpp`：ordered_bits + nth_fp 可直接替换现有 ULP 步进实现
- `src/process/components/optimizer/kernel/options.h`：三阶段参数配置可参考 StageSAT 的阶段切换阈值
- 退层 d² 目标：`src/instrumentation/insert_module/pen_runtime.cpp` 的 `compute_current_target_score`

### 5. 可量化对比项

- SMT-COMP QF_FP benchmark 中的浮点约束 → 可转为我们 LLVM pass + optimizer 求解的等价问题
- StageSAT 排除 NaN/Inf → 我们的 12 桶采样器包含 NaN/Inf，可在这些区域发现 StageSAT 遗漏的解

---

## [2] JIGSAW: Efficient and Scalable Path Constraints Fuzzing

**刊物信息**: IEEE S&P 2022（CCF-A 顶级安全会议）
**标签**: [A] JIT编译, 纯函数洞察, 梯度搜索, 路径约束

### 1. 核心问题

覆盖引导测试的**搜索吞吐量**（每秒评估的输入数）受限于两种瓶颈：全程序 fuzzer 的 fork/文件系统开销；SMT 符号执行器的公式求解开销。两者都无法最大化分支翻转速率 = 搜索吞吐量 × 搜索精度。

### 2. 核心方法

**关键洞察**：路径约束（symbolic executor 收集的 AST）是**纯无分支函数**——给定输入只有唯一输出。因此可 JIT 编译为原生机器码后极速求值。

**技术管线**：
1. DFSan-based concolic 引擎在 LLVM IR 层收集路径约束为 AST
2. AST → LLVM IR → LLVM ORC JIT 编译为原生函数（带参数归一化：变量/常量映射为函数参数）
3. 对 JIT 编译后的距离损失函数做梯度搜索（Matryoshka/Angora 风格）
4. AST 归一化实现 99.9% 函数缓存命中率——同结构约束复用已编译函数
5. 无锁数据结构实现线性多核扩展

**四分析协作**：Sensitivity（Hamming 距离找敏感位）+ Bitshare（跨兄弟节点复用）+ Typed minimization（数值类型梯度下降）+ Minimization（位级二进制梯度下降）

### 3. 实验结果

- **Benchmark**: readelf, objdump, nm, libpng, tiff2pdf, file, tcpdump, openssl, sqlite3, vorbis, mbedtls, libxml2, libjpeg-turbo
- **基线**: SMT solver（Z3, STP, Yices2, Bitwuzla）+ concolic executor（SymCC, SymQEMU, Fuzzolic, Angora, QSYM, Neuzz）+ AFL++
- **吞吐量**: 单核 637K inputs/sec（嵌套约束）/ 3.1M（单分支）；48 核 12.5M / 74.7M
- **求解速度**: 比 Z3 快 14.4x（嵌套）/ 119.7x（单分支）
- **端到端**: 7/16 FuzzBench 程序领先；libpng 48 核 18.1M inputs/sec vs libFuzzer 120 核 6.5M
- **缓存**: 归一化 AST 函数缓存 99.9% 命中率，3.3x 吞吐量提升

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **"路径约束是纯函数"的洞察** → 与我们的"前置可评估分支"纯度分析完全同源。JIGSAW 在运行时 JIT 编译已收集的约束；我们在编译时静态分析 IR 确定"入口可计算"的约束子集
- **JIT 编译 vs 字节码解释器** → JIGSAW 用 LLVM ORC JIT（重但极速）；我们用轻量字节码解释器（轻但足够快，<10μs/次）。两种方案的取舍可对比
- **AST 归一化缓存** → 我们的前置评估字节码可按分支结构哈希缓存，避免对相同结构的重复编译
- **四分析协作中的梯度搜索** → 与我们的 basinhopping+Powell 定位类似，但 JIGSAW 在 JIT 编译后的纯函数上做梯度下降（更快），我们在原始程序上做 Powell（更通用）

**4.2 与本项目实现的差异**

| 维度 | JIGSAW | 本项目 |
|------|------|------|
| 约束获取 | 运行时 concolic 收集 | 编译时静态分析 IR |
| 编译方式 | LLVM ORC JIT（运行时） | 字节码（编译时序列化） |
| 浮点支持 | ✗（仅位向量） | ✓（IEEE 754 全范围） |
| 搜索方法 | 梯度下降（单目标） | basinhopping + ULP refine（多阶段） |
| 覆盖反馈 | concolic 引擎路径调度 | branch distance + depth_gap |

**4.3 可直接应用到的代码位置**

- `docs/FRONT_EVALUABLE_BRANCH_DESIGN.md` 的字节码解释器设计：JIGSAW 的 AST 归一化缓存思想可用于我们的字节码池去重
- 前置可评估分支分析 pass 的"纯函数"判定规则：JIGSAW 的工作验证了我们 use-def 纯度递归判定的正确性

### 5. 可量化对比项

- JIGSAW 的 readelf/objdump/tcpdump benchmark → 我们可在这些程序上对比搜索吞吐量
- 48 核 12.5M inputs/sec → 评估我们的 basinhopping+Powell 在单次评估吞吐量上的差距
- 注意：JIGSAW 不支持浮点，我们的浮点 benchmark（fdlibm 25 个）是独有优势区间

---

## [3] Evoif: Recovering Fitness Gradients for Interprocedural Boolean Flags

**刊物信息**: ISSTA 2020（CCF-A 顶级测试会议）
**标签**: [A,B] 适应度梯度恢复, 跨过程布尔标志, 调和均值聚合

### 1. 核心问题

**跨过程布尔标志问题（IPF）**：当分支条件依赖被调用方法返回的布尔值（`if(z==true)` where `z=f(a,b)`），经典分支距离坍缩为 0 或 1，搜索失去梯度。作者在 150 个开源 Java 项目中发现 11.8% 的方法受 IPF 影响。

### 2. 核心方法

**轻量上下文敏感递归插桩**（不做语义保持变换）：

1. 对未覆盖的 IPF 分支，静态遍历程序依赖图到被调用 flag 方法中所有可能返回所需 flag 值的"必需分支"
2. 对这些必需分支插桩，计算**上下文敏感分支距离**（调用栈+执行轨迹区分调用点和循环迭代）
3. **递归调和均值聚合**：`distance(b,t) = k / Σ(1/distance(b,t)ᵢ)`——偏好最小距离但保持对所有距离的敏感性

**聚合公式的数学性质**：
- `∂distance/∂distanceᵢ` 在 `distanceᵢ` 最小时最大 → 最快沿最短距离下降
- 但 `distanceᵢ → ∞` 时 `∂distance/∂distanceᵢ → 0` → 仍保持对其他距离的敏感性（避免局部最优）

### 3. 实验结果

- **Benchmark**: 807 个非平凡 Java 方法，取自 150 个开源项目（SF100 + 50 补充大型项目如 Weka、JFreeChart）
- **基线**: EvoSuite（含其规则化可测试性变换），DynaMOSA 遗传搜索，100s 预算 × 10 次
- **覆盖率**: 51.1% vs 47.9%（EvoSuite），Mann-Whitney U p<0.0001
- **效果分布**: 255 方法"更好覆盖"，414"持平"，50"更差" → 改善 38.7% vs 退化 6.2%
- **迭代开销**: ~499 次迭代 vs ~681 次（平均），开销可接受

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **调和均值聚合公式** `k/Σ(1/dᵢ)` → 当多个前置可评估分支的 distance 需要聚合为单一 score 时，此公式优于我们的 `depth_gap + d/(1+d)`：
  - 对最小距离最敏感（最快接近最近目标）
  - 对所有距离保持敏感性（不会因一个远距离分支而饱和）
  - 可直接替换 `compute_current_target_score` 中的 raw_distance 聚合
- **IPF 梯度消失问题** → 与我们的 `d/(1+d)` 在大距离时饱和（梯度 → 0）本质相同。Evoif 的解决方案（递归恢复被布尔坍缩的连续距离）启发我们：前置可评估分支恢复被 depth_gap 整数坍缩的连续距离信息
- **上下文敏感插桩** → 对同一比较在不同调用点/循环迭代中区分距离——可用于我们的 `__pen` 插桩提升精度

**4.2 与本项目实现的差异**

| 维度 | Evoif | 本项目 |
|------|------|------|
| 语言 | Java | C（LLVM IR） |
| 搜索 | DynaMOSA 遗传算法 | basinhopping + Powell |
| 梯度恢复方式 | 运行时递归插桩 | 编译时静态分析 + 字节码 |
| 目标 | branch coverage | depth_gap + branch distance |
| 并发 | ✗ | ✓（多 worker） |

**4.3 可直接应用到的代码位置**

- `pen_runtime.cpp` 的 `compute_current_target_score`：调和均值聚合替换简单加法
- `docs/FRONT_EVALUABLE_BRANCH_DESIGN.md` §4.5 score 计算：前置多分支 distance 聚合可用调和均值

### 5. 可量化对比项

- IPF 检出率 11.8% → 可在我们的 67 benchmark 中统计同类问题的占比
- 覆盖率提升 3.2pp（51.1% vs 47.9%）→ 可比较我们前置评估引入后的覆盖率提升幅度

---

## [4] µFUZZ: Redesign of Parallel Fuzzing using Microservice Architecture

**刊物信息**: USENIX Security 2023（CCF-A 顶级安全会议）
**标签**: [A] 并发架构, 微服务, 状态分区, 零拷贝

### 1. 核心问题

现有并行 fuzzer 继承单实例的**串行同步循环**，依赖周期性语料同步 → 两大瓶颈：
- **阻塞 I/O**：文件/网络/锁操作使整个实例停滞，浪费 CPU 周期（实测 MySQL 单实例浪费 60.3%）
- **状态同步困境**：太晚（实例用过时本地状态 → 重复工作）或太频繁（巨大开销）。10 个并行实例 1 小时仅找到单实例 10 小时的 49% 新路径

### 2. 核心方法

**微服务架构**：将串行 fuzzing 循环分解为 4 个并发自包含微服务：
1. **语料管理**（corpus management）
2. **测试生成**（test case generation）
3. **测试执行**（test case execution）
4. **反馈收集**（feedback collection）

每个服务调度多个并行 worker。

**Output cache 解耦**：生产者和消费者之间用缓存解耦——一个服务阻塞 I/O 时，其他服务用缓存输出继续工作。

**两级状态分区**：
- 全局状态按服务分割（覆盖位图在反馈收集服务中）
- 每个服务的 worker 处理该服务状态的**唯一分区** → 所有 worker 用最新信息且无同步开销
- Worker 状态合并 = 简单指针传递（Rust `Arc`）

**实现**: 9534 行 Rust，Tokio 异步运行时，复用 AFL++ fork-server/havoc 变异/边覆盖。

### 3. 实验结果

- **Benchmark**: Magma（bug 检测 + 覆盖率）+ FuzzBench；5 台机器 × 48 虚拟核 × 24h × 5 次平均
- **基线**: AFLplusplus, AFLEdge, AFLTeam, AFLpp-FS
- **Bug 检测**: 20 bugs（vs AFL++ 14, AFLEdge 15, AFLTeam 12），3 个独家（PDF021, XML002, XML003），12 个最短 TTE
- **覆盖率**: 平均 24% 更多新边（vs AFL++），80% 更多（vs AFLTeam）
- **消融**: 状态分区贡献最大（+6 bug vs 无分区），并发和零拷贝各有贡献
- **新 bug**: 11 个 FuzzBench 已测程序中的新 bug（4 逻辑/6 内存/1 泄漏）

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **四微服务分解** → 直接映射到我们的"输入生成→优化器→执行器→覆盖率反馈"四元分离设计：
  - 语料管理 → 我们的种子池管理
  - 测试生成 → 我们的 12 桶输入生成器 + basinhopping 扰动
  - 测试执行 → 我们的目标函数执行
  - 反馈收集 → 我们的 `__pen` + `compute_current_target_score`
- **Output cache 解耦** → 我们的三元流水线中，优化器产出（优化后的输入点）可缓存在队列中，执行器按需消费——不阻塞优化器
- **两级状态分区** → 覆盖位图可按目标叶节点分区到不同 worker，每个 worker 负责一组目标，无需全局锁
- **零拷贝指针传递** → C++ 中用 `std::shared_ptr` 等价实现，避免覆盖位图的深拷贝

**4.2 与本项目实现的差异**

| 维度 | µFUZZ | 本项目 |
|------|------|------|
| 目标 | 通用 bug 发现 | 定向覆盖叶节点 |
| 变异策略 | AFL++ havoc 随机 | basinhopping + Powell 优化 |
| 状态分区依据 | 调用图边分区 | 目标叶节点分区 |
| 语言 | Rust | C++ |
| 浮点 | ✗ | ✓ |

**4.3 可直接应用到的代码位置**

- `src/process/` 下的进程架构设计：四微服务拆分可作为模块边界参考
- `src/shared/shared_state.cpp`：覆盖位图共享可改为两级分区方案
- `src/process/base_process/base_process.cpp`：output cache 队列实现

### 5. 可量化对比项

- Magma benchmark → 可在我们系统上跑 Magma 比较 TTE 和覆盖率
- 48 核 24% 更多新边 → 评估我们的多 worker 并行效率
- Rust vs C++ 并发性能 → 不直接影响，但可参考 Tokio 异步模型

---

## [5] Optimuzz: Optimization-Directed Compiler Fuzzing for Continuous Translation Validation

**刊物信息**: PLDI 2025（CCF-A 顶级 PL 会议）
**标签**: [A,B] 有向灰盒模糊测试, 选择性覆盖过滤, 目标选择, def-use靶向变异

### 1. 核心问题

翻译验证（TV）工具只能验证提供的输入程序的正确性，无法主动生成触发特定优化的输入。朴素 fuzzing+TV 组合在优化条件复杂时无效——通用 fuzzer 极少产生满足条件的输入。

### 2. 核心方法

**三步管线**：

1. **目标选择**：基于编译器更新的三种模式（新重写规则 / 条件放宽 / 条件收紧）选择编译器源码中的目标位置
2. **引导搜索（Selective-Coverage Search）**：在过程间控制流图（ICFG）上计算到目标的最短路径距离，**只计数通向目标的基本块/边的覆盖**——过滤无关覆盖噪声
3. **def-use 图靶向变异**：优先变异与上次变异节点相关的 def-use 链上的节点

**距离度量**：ICFG 最短路径距离（优于 AFLGo 的度量），只累计"切片"内的覆盖反馈。支持连续模式（每 commit）和批量模式。

### 3. 实验结果

- **Benchmark**: LLVM（24 个已知误编译 bug）+ TurboFan/V8（9 个 bug，6 个兼容）
- **基线**: FLUX, Alive-Mutate（LLVM）; Fuzzilli（TurboFan）
- **LLVM**: 复现 23/24 bug（中位 ~14min）；FLUX 近乎为 0；Alive-Mutate 仅 1 个（53min vs Optimuzz 14min）
- **TurboFan**: 4/6（Fuzzilli 0）
- **消融**: 无策略 6 → +引导搜索 22 → +靶向变异 23 → 证明两者均必要
- **新 bug**: 55 个新 LLVM 误编译 bug（含 1 个浮点 NaN 处理 bug），13 个已修复

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **选择性覆盖过滤** → 直接适用于我们的 scorer：当前 `__pen` 追记所有分支覆盖，但很多分支与当前目标叶节点无关——应过滤掉只保留目标祖先链上的覆盖。这减少噪声，让 depth_gap 更精确
- **目标选择策略** → 三种更新模式可泛化为"新叶节点 / 条件变更叶节点 / 深层叶节点"三类，用于优先分配计算资源
- **def-use 图靶向变异** → 我们的 basinhopping 扰动可按 def-use 链定向——而非均匀随机扰动
- **ICFG 最短路径距离** → 可用于在多未覆盖叶节点间选择"最容易到达"的目标

**4.2 与本项目实现的差异**

| 维度 | Optimuzz | 本项目 |
|------|------|------|
| 领域 | 编译器优化验证 | 通用浮点程序覆盖 |
| 目标来源 | 编译器源码位置 | LLVM 分支叶节点 |
| 验证后端 | Alive2/TurboTV | 无（覆盖率即目标） |
| 距离 | ICFG 最短路径 | branch distance + depth_gap |
| 变异 | def-use 靶向 | basinhopping + ULP refine |

**4.3 可直接应用到的代码位置**

- `pen_runtime.cpp` 的 `compute_current_target_score`：选择性覆盖过滤——`__pen` 只为目标祖先链上的分支记分
- `src/process/worker_process.cpp`：目标选择策略——按"可达性 + 深度 + 历史难度"排序未覆盖叶节点
- `src/process/components/optimizer/kernel/basinhopping.cpp`：def-use 靶向扰动——扰动方向偏向与当前目标约束最相关的参数维度

### 5. 可量化对比项

- LLVM 24 个已知 bug → 可在我们系统上将这些 bug 的触发条件转化为覆盖目标比较 TTE
- 选择性覆盖过滤的消融数据（base 6 → GS 22）→ 评估我们过滤无关覆盖后的 depth_gap 精度提升

---

## [6] JFS: Just Fuzz It — Solving FP Constraints using Coverage-Guided Fuzzing

**刊物信息**: ESEC/FSE 2019（CCF-A 顶级 SE 会议）
**标签**: [B] 浮点SMT, 覆盖率引导, LibFuzzer, smart seeds

### 1. 核心问题

SMT 求解器在浮点约束上可扩展性差——位爆炸为 SAT 后规模爆炸。论文调查：覆盖率引导的变异式模糊测试能否作为浮点 SMT 求解的有效且互补的替代方案？

### 2. 核心方法

**JFS（Just Fuzz-it Solver）**：将 SMT 公式编码为 C++ 程序——
- 自由变量映射为输入缓冲区字节
- 每个合取项变为一个 `if` 分支（约束满足 = 不进入 if）
- 存在 `target` 位置，仅当所有约束满足时可达

用 **LibFuzzer** 覆盖率引导搜索到达 target 的输入。

**关键设计**：
- 公式简化（Z3）：减少约束数量和复杂度
- 等式提取：减少输入缓冲区大小
- **Smart seeds**：NaN（所有位模式）、±Inf、±0、公式中的常量值
- Fail-fast vs Try-all 两种程序编码
- 运行时库实现 SMT-LIBv2 浮点语义

### 3. 实验结果

- **Benchmark**: 1344 个 SMT-COMP benchmark（QF_FPfs 160, QF_BVFPfs 702, QF_BVfs 482）
- **基线**: 7 个 solver——COLIBRI, CORAL(AVM/PSO), CVC4, goSAT, MathSAT5, XSat, Z3
- **QF_FPfs**: JFS-LF-SS 114/160（第 3，仅次于 MathSAT5 125），优于 Z3(102) 和 JFS-NR(91 随机)
- **互补性**: JFS 解决了其他 solver 遗漏的实例，在 86 个 benchmark 上比 MathSAT5 更快
- **QF_BVfs**（纯位向量）: 仅 22/482（不如 Z3 的 419）——浮点是 JFS 的优势区间

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **Smart seeds 设计** → 我们的 12 桶采样器已覆盖 NaN/Inf/零/特殊值，但 JFS 的"公式常量值作为种子"策略可补充——在生成器中提取目标函数中出现的常量作为采样偏置
- **约束→if 分支编码** → 与我们 `__pen` 插桩后分支距离引导的逻辑一致：每个分支条件 = 一个约束，满足 = 到达目标
- **覆盖率引导替代 SMT 求解** → 验证了我们的路线（数值优化器 + branch distance 引导）在浮点域的可行性

**4.2 与本项目实现的差异**

| 维度 | JFS | 本项目 |
|------|------|------|
| 搜索方法 | LibFuzzer 随机变异 | basinhopping + Powell 优化 |
| 梯度信号 | 代码覆盖率（粗粒度） | branch distance + depth_gap（细粒度） |
| 目标 | SMT SAT | 分支叶节点覆盖 |
| 精度 | 无 ULP 精修 | ULP refine 精确到位 |
| 输入生成 | LibFuzzer 内置 | 12 桶马氏链采样器 |

**4.3 可直接应用到的代码位置**

- `src/process/components/input_generator.cpp`：从目标函数常量表提取种子值，添加到字典桶
- SMT-LIB 语义运行时库 → 我们的前置评估字节码解释器可参考其浮点语义实现

### 5. 可量化对比项

- QF_FPfs 160 个浮点 benchmark → 可在等价 LLVM 函数形式上对比 JFS 覆盖率引导 vs 我们优化器引导
- 1344 benchmark 总集 → 直接比较 SAT 求解率和覆盖率
- JFS 的 smart seeds vs 我们 12 桶采样器 → 可设计消融实验

---

## [7] Lyso: From Alarms to Real Bugs — Multi-target Multi-step Directed Greybox Fuzzing

**刊物信息**: USENIX Security 2025（CCF-A 顶级安全会议）
**标签**: [A,B] 多目标有向模糊测试, 步进式引导, seed density

### 1. 核心问题

现有 DGF 工具在验证静态分析结果时无效——不感知单个告警的语义信息（程序流/源到汇路径）和多个告警间的关联（共享根因）。

### 2. 核心方法

**首个多目标多步 DGF（MTMS-DGF）**：

**跨目标直接性（Inter-target directness）**：
- 将有共享根因的相互依赖告警分组
- 优先覆盖重叠区域的 seed → "一石多鸟"

**目标内直接性（Intra-target directness）**：
- 将每个目标分解为 CFG/DFG 子步骤（源到汇路径）
- 按深度/距离指标序列引导

**Seed density power schedule**：提升稀有告警的探索能量

**快速步进追踪系统**：空间高效地记录 seed 在各步骤上的覆盖

### 3. 实验结果

- **Benchmark**: Magma（libpng, libtiff, libsndfile, SQLite, Poppler 等），10 次 × 24h
- **基线**: AFL, MOPT, AFL++（覆盖率）; AFLGo（STSS-DGF）; Titan, FishFuzz（MTSS-DGF）; SelectFuzz（MTMS-DGF）
- **TTE 加速**: 平均 12.17x；vs AFLGo 13.89x；vs Titan/FishFuzz 21.09x；vs SelectFuzz 2.43x
- **新漏洞**: 18 个（16 确认，7 CVE）

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **跨目标直接性** → 直接适用于我们的多目标 worker 分配：将共享前置分支的叶节点分组，一个输入可同时推进多个目标 → 提高单次评估的"性价比"
- **目标内步进式引导** → 与我们的 depth_gap + branch distance 类似：depth_gap = 到还有几层步骤，branch distance = 当前最近步骤的接近度
- **Seed density power schedule** → 可用于我们的输入筛选——对长期未推进的目标增加采样权重
- **步进追踪系统** → 可用于追踪每个候选输入在目标祖先链各层的满足情况

**4.2 与本项目实现的差异**

| 维度 | Lyso | 本项目 |
|------|------|------|
| 目标来源 | 静态分析告警 | LLVM 分支叶节点 |
| 步骤来源 | CodeQL 数据流（源到汇） | 控制流树（祖先链） |
| 距离 | 步骤级深度/距离 | branch distance + depth_gap |
| 跨目标 | 告警根因共享分组 | ⚠ 无（当前每 worker 独立目标） |
| 浮点 | ✗ | ✓ |

**4.3 可直接应用到的代码位置**

- `src/process/worker_process.cpp`：跨目标分组——分析叶节点间的共享前置分支，将共享多的目标分配给同一 worker
- `src/process/components/optimizer/optimizer.cpp`：seed density → 在输入池中按"推进稀有目标的潜力"排序
- `pen_runtime.cpp`：步进追踪 → 记录每个候选输入在目标祖先链各层的满足/不满足状态

### 5. 可量化对比项

- Magma benchmark → 可比较 TTE 和覆盖率
- 12.17x 平均加速 → 评估我们的优化器引导 vs 纯覆盖引导的差异
- 跨目标分组的消融数据 → 评估我们引入跨目标共享前置分支分组后的效率提升

---

## [8] Selective Concolic Testing

**刊物信息**: FM 2026（形式化方法旗舰会议）
**标签**: [A,B] 选择性符号化, MDP策略优化, 约束依赖聚类, FDLIBM benchmark

### 1. 核心问题

符号执行与随机测试的原则性结合缺乏形式化基础——特别是**决定哪些输入变量符号化、哪些随机化**。先前工作假设全符号化，本文形式化"选择性符号化"。

### 2. 核心方法

**MDP 建模**：
- 状态 = 已覆盖语句集
- 动作 = 将每条路径条件 PC 划分为 `PC_r`（随机求解）∧ `PC_c`（SMT 求解）
- 奖励 = 覆盖增益；代价 = SMT 求解开销 + 采样低效
- 求精确最优策略不可行（指数状态空间 + model-counting 难度）

**近似策略**：
1. Laplace 平滑的转移概率图（从观测轨迹估计）
2. 概率引导的分支选择（奖励迭代）
3. 约束划分：依赖图 + METIS 聚类 + SVM 预测求解超时 → 每个子约束分配 PC_r 或 PC_c

**实现**: KLEE + JFS

### 3. 实验结果

- **Benchmark**: GNU GSL 421 函数 + Cephes 114 + FDLIBM 41 = 576 个真实浮点数学库函数
- **基线**: O（优化组合 ICSE'18）, PS（概率+Z3）, PR（概率+JFS）, RCN（KLEE 默认）
- **结果**: GSL/Cephes 覆盖率比 SOTA 高 36.89%，等效覆盖率 12.08x 加速；FDLIBM 与 SMT 方法持平（-3.44% vs PS）但比纯随机高 157.42%
- **混合比例**: GSL/Cephes 24.03% 约束用混合策略，FDLIBM 50.82%

### 4. 与本项目模块映射

**4.1 直接可借鉴的机制**

- **MDP 约束划分** → 直接映射到我们的"前置可评估分支 vs 执行依赖分支"分配：前置可评估 = PC_r（入口直接求值，低成本），执行依赖 = PC_c（需运行 + branch distance，高成本）。MDP 框架可形式化我们的两层策略
- **约束依赖图 + METIS 聚类** → 对前置可评估分支按变量依赖关系聚类——共享参数的分支聚为一组，一组内可共享中间计算结果
- **SVM 超时预测** → 可预测一个叶目标的优化求解难度，用于目标选择策略：难目标降低优先级或增加 basinhopping 迭代次数
- **FDLIBM 41 函数** → 直接可比较的 benchmark 子集

**4.2 与本项目实现的差异**

| 维度 | Selective Concolic | 本项目 |
|------|------|------|
| 框架 | KLEE + JFS（符号+随机） | basinhopping + ULP refine（数值优化） |
| 划分依据 | 依赖图聚类 + SVM 超时 | use-def 纯度（语法级） |
| 策略 | MDP 最优策略近似 | 两层静态判定 + 字节码 |
| 覆盖目标 | 语句级 | 分支叶节点级 |
| 浮点 | ✓（QF_BVFP + JFS） | ✓（IEEE 754 全范围） |

**4.3 可直接应用到的代码位置**

- `docs/FRONT_EVALUABLE_BRANCH_DESIGN.md` 的两层规则：MDP 可形式化"何时用前置评估（PC_r）vs 何时依赖执行（PC_c）"的决策
- `src/process/worker_process.cpp`：SVM 超时预测 → 按目标难度排序 worker 任务队列
- 前置分析 pass：依赖图聚类 → 对共享参数的前置分支做计算复用

### 5. 可量化对比项

- FDLIBM 41 函数 → 直接在相同 benchmark 上比较覆盖率
- GSL 421 + Cephes 114 → 扩展我们的 benchmark 集进行比较
- 12.08x 加速 → 评估我们的优化器 vs KLEE+JFS 的效率差异
- 混合比例 24-50% → 评估我们的前置可评估分支占比是否匹配