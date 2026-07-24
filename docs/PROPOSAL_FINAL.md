# 综合提案：参数纯度驱动的浮点程序覆盖测试框架

## 1. 论文定位与核心贡献

### 1.1 核心一句话

真实世界浮点程序中约 80% 的分支条件具有"参数纯度"——
其计算依赖仅追溯到函数参数，不依赖执行状态。我们利用这一
被忽视的程序结构性质将测试评估成本从二分模式（廉价生成 vs
昂贵执行）重整为三分模式（~10μs 静态预计算 + ~ms 执行 +
Dual-Regime Brent 双线维护跨层过渡），以零精度损失取代学
习代理，将求解器有效域作为生成器分布的一阶设计约束，按
双向质量信号动态分配生成与求解阶段的时间配比。

### 1.2 四贡献结构

| 贡献 | 定位 | 强度 | 一句话 |
|------|:---:|:---:|------|
| C1 参数纯度前置预计算 | 核心 novelty | 强 | 编译时静态识别 ~80% 分支可从参数求值，字节码化后入口 ~10μs 求值，零执行、零训练、零误差 |
| C2 自适应 IEEE 754 输入生成器 | 独立贡献 | 中强 | 编译时常量→桶初始权重提升 + DARWIN ES 桶概率运行时自适应（全部 12 桶统一）+ KDE 桶内密度集中（EDA 30 年先例迁移到 testing） |
| C3 双向自适应配比 | 独立贡献 | 中强 | 生成器侧与求解器侧双向反馈连续调整阶段时间配比，按分支类型友好程度差异化 |
| C4 Dual-Regime Brent | 独立贡献 | 中强 | 同层内用纯 Σg 保留完整梯度，层切换时切到归一化公式做过渡判断，双线历史并行维护不重启优化器 |

### 1.3 目标档位

- **稳妥**：ISSTA / ICST（C1 独立可过审）
- **争取**：ICSE / FSE（C1+C2+C3+C4 四贡献系统论文 +
  SV-Benchmarks 权威对比 + 完整消融）
- **不追求**：PLDI / S&P（需形式化理论或现象级结果）

### 1.4 不是独立 claim 的部分（Implementation/Evaluation 支撑）

| 模块 | 定位 | 已有先例 | 不独立的原因 |
|------|------|------|------|
| 分支解析层 | Implementation | REDQUEEN (NDSS'19) | 常量注入已被顶会发表 |
| affected_params 限定扰动 | Implementation | Optimuzz (PLDI'25) | def-use 靶向已被顶会发表 |
| Thompson 采样目标选择 | Implementation | RLTG/T-Scheduler | 目标选择是成熟子领域 |
| 一次执行多目标打分 | Implementation | Lyso (USENIX'25) | 跨目标直接性已被顶会发表 |
| Diversity Encoding | Implementation | Carrasco (ICST'25) | 位级分支插入已发表 |
| Sampling Mutator | 消融对比项 | Carrasco (ICST'25) | XOR/OR 组合已发表 |
| 多 worker 协同进化 | Implementation | Jiao (Inf.Sci.'25) | 多种群 ES 已发表 |
| 微服务并发 | 不写 | µFUZZ/DynamiQ | 与核心 claim 无关 |

---

## 2. 权威 Benchmark

### 2.1 主套件

**SV-Benchmarks Floats**（Test-Comp / SV-COMP 官方）

- 下载：https://gitlab.com/sosy-lab/benchmarking/sv-benchmarks
- 子集：
  - float-benchs：48 个小程序（经典算法、NaN/舍入、Newton、控
    制理论滤波器、IEEE 754 单/双精度）
  - float-newlib：48 个 Newlib libm 数学函数提取
- 指标：branch coverage（Test-Comp coverage-branches.prp）
- 独立使用：CBMC / ESBMC / CPAchecker / KLEE / Symbiotic /
  FuSeBMC 等几十个独立工具
- 我们在这套上的结果可直接与 Test-Comp 参赛者对比

### 2.2 辅助套件

**FP-Bench**（S&P 2026 ConcoLLMIC 使用）
- 30 个 FP C 程序（含 KLEE 变体）
- 下载：https://github.com/zhaohuanqdcn/fp-bench
- 用途：直接对比 ConcoLLMIC

**FPGen**（ICSE 2020）
- 27 个程序（3 求和 + 9 矩阵 + 15 GSL）
- 下载：https://github.com/ucd-plse/FPGen
- 用途：三角验证

### 2.3 当前 67 benchmark 的处理

- 保留作为补充实验
- 主结论由 SV-Benchmarks Floats 驱动

---

## 3. C1 参数纯度前置预计算（核心贡献）

### 3.1 核心机制

编译时对 LLVM IR 每个 CmpInst 做 use-def 纯度分析：
- 第一层：operand 全纯（Argument/Constant/纯算术/readnone
  Call），无 PHI/Load/非 readnone Call → 可前置
- 第二层：遇 PHI 追问 incoming value 是否全纯 + selector
  是否在可解集 + 无自指闭包 → PHI 穿透
- 按拓扑依赖迭代至不动点

对可前置的 CmpInst 序列化 use-def 子 DAG 为字节码，写入
front_eval.bin。

运行时入口对任意候选输入 ~10μs 求值，写入覆盖位图，
compute_current_target_score 读到抬升后的 max_satisfied_
depth，score 自动改善。

### 3.2 参数纯度 P(f) 的度量

```
P(f) = (前置可评估分支数) / (总分肢数)
```

编译时静态属性，不随输入变化。

**验证目标**：SV-Benchmarks Floats 上的 P(f) 均值 ≥ 60%
（主 claim 成立）；nmea 94%、fdlibm 75%（手工验算值）。

### 3.3 编译管线

```
clang -fno-math-errno -fno-trapping-math -O0 -emit-llvm foo.c -o foo.bc
opt -passes=mem2reg,function-attrs,insert-cover foo.bc -o instrumented.bc
```

三条改动均不改变 benchmark 的执行结果和覆盖率（benchmark 不
读 errno、mem2reg 只重组 IR、function-attrs 只加元数据）。

### 3.4 C1 同时为 C2 产出的编译时信息

C1 的 LLVM pass 除了字节码化，还顺带产出以下信息供 C2 使用：

1. **所有 CmpInst 中的 ConstantFP 值**：不区分直接/间接比较，
   全数提取——用于 C2 的字典桶常量注入和桶初始权重配置
2. **每个 ConstantFP 对应的 IEEE 754 桶归属**：如 36.0→B4、
   1e15→B8——用于 C2 的桶初始权重提升
3. **affected_params**：每个 CmpInst 反向 use-def 到 Argument
   的参数索引集（用于 §7 分支感知扰动）

---

## 4. C2 自适应 IEEE 754 输入生成器（独立贡献）

### 4.1 设计概述

C2 = 编译时常量初始化 + 运行时 ES 自适应 + KDE 密度集中。
三个核心机制无冗余、无 bias 叠加：

```
编译时（C1 pass 增量产出）
  1. 提取所有 CmpInst 中的 ConstantFP → 计算对应的 IEEE 754 桶
  2. 对应桶初始权重直接提升（如 36.0→B4 权重 ×1.5）
  3. B8-B11 初始权重 ×0.25（能力域外降权但保留余地——不归零）
  4. 常量值注入字典桶作种子增强

运行时自适应
  5. DARWIN ES 桶概率更新（全部 12 桶统一参与——B8-B11 不排除）
  6. KDE 桶内密度集中（EDA 30 年先例迁移到 testing）
```

**设计理由**：此前方案含 per-branch bias 叠加在 P 上，冗余且冲突。
编译时常量已知对应桶 → 直接调整桶初始权重即可，不需额外的
bias 机制。运行时全靠 ES + KDE 自适应——"越用越聪明"由 ES
的成功桶升权/失败桶降权实现。

### 4.2 编译时常量提取与桶初始权重配置

```
C1 pass 增量产出：
  for each CmpInst b:
    if b.rhs 是 ConstantFP(C):
        constants.add(C)
        bucket = classify_to_IEEE754_bucket(C)  # 如 36.0→B4, 1e15→B8
        initial_weight_boost[bucket] += 1.5     # 该桶初始权重提升
    if b.lhs 是 ConstantFP(C):
        同上

    # 不区分直接/间接比较——全数提取——留余地
    # 位操作常量（如 0x7ff00000）也会被提取——保证极端值附近有采样

全量桶权重初始梯度：
  B0-B2: 不变（零和次正规数需要覆盖）
  B3-B5: × 1.5（常量集中区 + 求解器有效域内）
  B6-B7: 不变（整数边界需要覆盖）
  B8-B11: × 0.25（求解器有效域外——但保留余地不归零）

B8-B11 只降权不归零的原因：
  - NaN/Inf 检查分支需要 B10-B11 值域触发
  - 位操作分支的 __HI(x) 对任何量级输入都有定义
  - 运行时 ES 统一管理——大值成功时自动恢复权重
```

### 4.3 运行时自适应：DARWIN ES 桶概率更新

迁移自 DARWIN (NDSS'23 Distinguished Paper Award) 的
(μ+λ)-Evolution Strategy——参数迁移自论文源码验证值：

```
参数（迁移自 DARWIN 源码 github.com/TUDA-SSL/DARWIN）：
  μ = 1（单父代——我们的 basinhopping 每轮单线程）
  λ = 4（4 个子代 = 4 个扰动候选——与 DARWIN _lambda 4u 一致）
  扰动 = 对 P 的一个随机桶概率做 ±10% 扰动
         （DARWIN 源码用 binary one-bit flip——我们用连续版
          因为桶概率是连续值不是二值）
  reward = depth_improvement（C4 信号——布尔：有改善/无改善）
  选择 = (μ+λ) 精英——子代严格优于父代才替换
         （与 DARWIN 源码 _childrenFitness[best] > _parentsFitness 一致）
  初始化 = 编译时预配置的 P（含常量桶提升 + B8-B11 降权）
  更新频率 = 每 basinhopping 轮一次

全部 12 桶统一参与（B8-B11 不排除）：
  if depth_improved and best_input 落在 bucket_k:
      P[k] *= 1.1              # 成功桶升权 10%
  elif not depth_improved and candidate 落在 bucket_k:
      P[k] *= 0.95             # 无效桶降权 5%
  P = normalize(P)

大值成功时 B8-B11 自动恢复——例如触发 NaN 检查分支后
B10-B11 权重回升
```

### 4.4 运行时密度精化：KDE 桶内密度集中

迁移自 EDA（Estimation of Distribution Algorithms）30 年先例
——KDE-EDA（Luo & Qian 2009 KEDA, IEEE ASCC; Soloviev et al.
IEEE TEVC 2023 SPEDA）。在 fuzzing/testing 领域是首次实例化。

```
每桶维护历史成功值列表（100 个成功样本后启动 KDE）：
  success_values_in_bucket_k = [v1, v2, ..., v100]

用 gaussian_kde 拟合+采样：
  kde = scipy.stats.gaussian_kde(success_values_in_bucket_k)
  new_value = kde.resample(1)

效果：桶 B5 原始范围 [100, 10000]
  - 历史成功值集中在 [300, 700]
  - KDE 拟合后采样密度自动集中在 [300, 700]
  - [100, 300) 和 (700, 10000] 采样密度极低
  - 等效于"在求解器有效域内自适应聚焦"——连续密度集中

开销：N=100 时每次 KDE 采样 ~1μs；N=10000 时 ~100μs
  ——远小于 basinhopping 执行 ~1ms——不构成瓶颈

KDE 覆盖了桶边界精化的功能——不需单独的边界精化机制。
KDE 是连续版的边界精化——更优雅、不需离散调边界、不需
百分位计算、不需收窄上限约束。

引用与定位：
  - Luo & Qian 2009 (KEDA, IEEE ASCC) — KDE-EDA 直接先例
  - Soloviev et al. IEEE TEVC 2023 (SPEDA) — 最新 KDE-EDA 顶刊
  - 论文中定位："EDA 在优化域做连续密度自适应已有 30 年——
    但从未迁移到 fuzzing/testing 的 IEEE 754 输入域。我们的
    C2 是 EDA 的 KDE 密度自适应在浮点测试输入生成的首次实例化。"
```

### 4.5 C2 的完整运行时流程

```
每轮 basinhopping 开始：
  1. 当前目标分支 b = Thompson 采样选出的未覆盖叶节点
  2. 从 12 桶马氏链按 P（ES 维护中）采样 8 个参数值
  3. 若桶已有 KDE（成功样本>100）→ 桶内用 KDE 密度采样
     否则 → 桶内均匀采样
  4. front-eval 入口求值 → 虚拟深度（C1 的预筛）
  5. 虚拟深度 < 阈值 → 丢弃不投入 basinhopping → 回到 2
     虚拟深度 ≥ 阈值 → 投入 basinhopping + Dual-Regime Brent

每轮 basinhopping 结束：
  6. 更新 P（ES：成功桶 ×1.1 / 失败桶 ×0.95 / 归一化）
  7. 更新 success_values → 可能触发 KDE 启动（>100 样本）
  8. 每 10 轮多 worker 共享 30% 混入全局最优 P
```

### 4.6 C2 的 novelty claim 表述

> "We introduce an adaptive IEEE 754 input generator combining
> three mechanisms: (1) compile-time constant extraction from
> branch conditions with direct bucket-weight initialization,
> (2) DARWIN Evolution Strategy adaptation of all 12 bucket
> probabilities using solver depth-improvement as reward
> (migrated from NDSS'23 with exact parameter configuration),
> and (3) KDE-based intra-bucket density concentration —
> transferring 30 years of EDA continuous-density adaptation
> to floating-point test generation for the first time. Unlike
> prior adaptive generators (DARWIN, ShapFuzz, Finch) that
> adapt at runtime without compile-time branch structure or
> operate at byte granularity, our C2 uses C1's compile-time
> constant extraction as a lightweight initialization prior,
> and C4's measured effective range as a capability constraint."

---

## 5. C3 双向自适应配比（独立贡献）

### 5.1 与先验的差异

| 维度 | Driller | QSYM | EcoFuzz | 本方案 |
|------|:---:|:---:|:---:|:---:|
| 两阶段概念 | ✗ | ✓ | ✗ | **✓** |
| 动态调整 | 故障触发 | 固定 | 种子层 MAB | **阶段层连续** |
| 双向信号 | 单向 | ✗ | 单向 | **双向** |
| 分支类型感知 | ✗ | ✗ | ✗ | **✓** |
| 阶段感知 | ✗ | ✗ | 种子三状态 | **连续配比** |

### 5.2 配比公式

```
gen_yield_rate = newly_covered_in_T1 / T1_elapsed
solve_yield_rate = newly_covered_in_T2 / T2_elapsed

R = T_generate / T_solve
R_new = R × (solve_yield_rate /
             (solve_yield_rate + gen_yield_rate))
      × (1 + α × branch_type_favorability)

branch_type_favorability =
    (+count_range_branches - count_equality_branches) / total

α = 0.1  （经验系数，避免极端偏移）
```

连续性保证：每 N 轮按 yield_rate 比例调整而非二值切换，
避免抖动。

阶段感知：求解初期 gen_yield_rate 高 → R 保持高位；后期
gen_yield_rate 降 → R 自动下行。

---

## 6. 求解器完整公式与参数

### 6.1 求解器整体架构

```
generate_input (C2 自适应生成器)
  ↓
evaluate_front_branches (C1)      ← ~10μs 前置求值
  ↓
__function_under_cover_entry       ← 实际执行
  ↓
compute_score (Dual-Regime Brent)  ← 双线维护（C4）
  ↓
basinhopping (niter=30, adaptive stepsize)
  │  ├ minimize_with_powell (per perturbation)
  │  │   ├ Dual-Regime Brent 线搜索（C4 核心）
  │  │   │   ├ same_layer regime: Σg 历史 + 抛物线插值
  │  │   │   └ transition regime: depth+normalize 历史 + 过渡判断
  │  ├ metropolis acceptance (T=1.0)
  │  └ adaptive_stepsize (interval=50, target=0.5)
  ↓
ulp_refine (ordered_bits, depth_progress_signal)
  ├ platform-skip (2^k step probing)
  ├ bracket doubling (k_max=1<<40)
  └ cached-boundary binary search
  ↓
exit / next target (Thompson)
```

### 6.2 C4 Dual-Regime Brent（独立贡献）

#### 6.2.1 设计原则

Brent 线搜索内部**同时维护两套函数值历史**：

- **同层公式（Σg 历史）**：梯度性质完整，用于同层内抛物
  线插值和接受/拒绝判断
- **跨层公式（depth+normalize 历史）**：吸收发现惩罚、保
  证深度优先，用于层切换过渡判断

Brent 按当前 regime 选择用哪一套历史做插值/比较——不重启
优化器、不丢失方向记忆。

#### 6.2.2 双线公式

**同层公式**（梯度性质好，>95% 时间内使用）：

```
objective_Σg(u) = Σ_{b ∈ solvable_unsat_at_current_depth} Huber(d(b), T)
```

Huber 损失：

```
g(d) = d²            当 d ≤ T = 1e9
g(d) = T² + 2T(d-T)  当 d > T = 1e9
```

梯度：二次区内 ∂g/∂d = 2d（线性增长不饱和）；线性区内
∂g/∂d = 2T = 2e9（恒定不饱和）。d→0 时梯度→0 是自然的
"越近越细"行为。

**跨层公式**（吸收发现惩罚，层切换时使用）：

```
objective_depth(u) = depth_total(u) + normalize(Σg_all(u))

normalize(Σg) = Σg / (Σg + M)
M = T² = 1e18
```

归一化项 ∈ [0, 1)——depth_total 的整数部分严格优先。
进层时 depth 减 1 → objective_depth 至少减 (1 - 1) = 0，
但归一化项增量 <1 → objective_depth 严格递减——无发现惩罚。

**两类分支一视同仁**：前置分支和非前置分支在 depth_total
中各贡献 +1（满足时），在 Σg 中等权参与——区别只在信息可
见性（哪些 d 能算出来），不在满足价值。

**求解器能力域排除**：d > 1e15 的分支不进入 Σg（Powell
算不动），但分支本身仍算未满足影响 depth_total。

#### 6.2.3 两套历史的并行维护

每次 Brent 评估候选点 u 时，**同时计算两套值**：

```python
class Dual_Regime_Brent:
    # 同层历史
    x_Σg, w_Σg, v_Σg, fx_Σg, fw_Σg, fv_Σg
    # 跨层历史
    x_dep, w_dep, v_dep, fx_dep, fw_dep, fv_dep
    # 当前 regime
    current_regime = "same_layer"

    def evaluate(u):
        Σg = compute_Σg(u)      # 同层公式
        dep = depth_total(u) + Σg / (Σg + M)  # 跨层公式

        # 两套历史各自更新（各管各的比较/淘汰/插值）
        update_history_Σg(u, Σg)
        update_history_depth(u, dep)

        # 检测 depth 变化决定 regime
        if depth_total(u) < depth_total(x_Σg):
            current_regime = "transition"  # 进层
        elif depth_total(u) > depth_total(x_Σg):
            return rejected  # 退层 → 拒绝
        # 几次迭代后 depth 稳定 → current_regime 切回 "same_layer"
        return (u, Σg) if current_regime == "same_layer" else (u, dep)
```

两套历史在每次评估时**并行更新**——切换 regime 时直接用
另一套历史做插值/比较，**不需要坐标系转换、不需要常数
平移、不需要重启 Brent**。

#### 6.2.4 Regime 切换逻辑

```
Brent 评估 u：
  1. 算 depth_total(u)
  2. 算 Σg(u) 和 depth+normalize(Σg(u))
  3. 更新两套历史
  4. 判断 regime:
     if depth_total(u) < depth_total(current_best):
         current_regime = "transition"
         用 depth 历史做几次过渡迭代，确认层进入
         切回 current_regime = "same_layer"
     elif depth_total(u) > depth_total(current_best):
         # 退层 → 置 fu 为 +∞ → Brent 拒绝
     else:
         # 同层 → 用 Σg 历史正常 Brent 优化
```

过渡完：current_regime 切回 "same_layer"，Brent 继续用
Σg 历史做插值——这套历史在过渡期间**也在更新**——所以切
回时 Σg 历史是最新的，不需要做"坐标系转换"。

#### 6.2.5 双线公式的互补性

| 维度 | 同层公式 Σg | 跨层公式 depth+normalize(Σg) |
|------|:---:|:---:|
| 梯度有效性 | ✓（二次区2d、线性区2T恒定） | ✗（归一化压缩大距离梯度） |
| 发现惩罚 | ✗（新揭示分支使Σg反增） | ✓（归一化后增量<1，depth优先） |
| 深度优先 | ✗（无depth项） | ✓（depth整数部分严格优先） |
| 适用场景 | 同层内连续优化 | 层切换过渡判断 |

两套公式**优劣互补**——同层用 Σg 保留完整梯度、跨层用
归一化保证深度优先和不发现惩罚。Brent 通过 regime 切换
自动选择适合的公式——**不需要任何额外参数**（T 和 M 已
由 C2 的能力域分析确定）。

#### 6.2.6 实现要点

- Brent 内部对每个评估点同时算两套值——额外开销仅 1 次
  normalize 计算（可忽略）
- 两套历史各维护 3 个点 (x/w/v, fx/fw/fv)——额外存储
  6 个 double，可忽略
- regime 切换逻辑只需比较 depth_total 整数——O(1)
- Powell 外层和 basinhopping 外层**完全不感知** regime
  切换——它们看到的是 Brent 返回的最优点

### 6.3 basinhopping 参数详表

| 参数 | 当前值 | 建议值 | 来源 | 机制 |
|------|:---:|:---:|------|------|
| niter | 2 | 30 | StageSAT (PLDI'26) | basinhopping 内部扰动次数 |
| stepsize 正常 | 300 固定 | max(300, \|x\|×0.01) 逐维 | FIzzer (TechRep'23) | 量级感知扰动 |
| stepsize 退化 | 无 | ×100 放大 | StageSAT is_r1_bad | 困在高原时大步逃逸 |
| Metropolis T | 1.0 | 1.0 | scipy 默认 | 接受率温度 |
| adaptive interval | 50 | 50 | scipy 默认 | 自适应步长调整间隔 |
| 提前退出 | 无 | 连续 8 轮无改善 | Entropic (FSE'20) | 信息熵递减停止信号 |

### 6.4 退化模式切换

```
is_r1_bad = (consecutive_no_improve >= 0.7 × niter)
            AND (best_score > 0.9 × target_depth)

if is_r1_bad:
    effective_stepsize = baseline × 100
else:
    effective_stepsize = max(300, |x_i| × 0.01)
```

### 6.5 Powell 线搜索（Bracket + Brent）

**Bracket 构建**（line_search.cpp:67-177）：

```
从 alpha ∈ [0,1] 开始，黄金比例 1.618 向外扩展
grow_limit = 110, max_iterations = 1000
要求三点 f 形成 V 形（cond1 = fb < fa AND fb < fc）
失败 → recover_from_bracket_error 返回最优已知点
```

**Dual-Regime Brent 收缩**（line_search.cpp:179-322 改造）：

```
双线历史并行维护
同层 regime: 用 Σg 历史做抛物线插值
过渡 regime: 用 depth+normalize 历史做接受/拒绝
切换时不需要重启——两套历史各自完整
xtol = 1e-10, max_iterations = 500
```

**1e16 精度悬崖的解决**：

- 1e16 处 ULP = 2.0 → Brent 扰动 ±1 产生的 f 差异 < ULP →
  三点 f 值相等 → bracket 失败
- Huber g(d) 在大 d 处梯度恒定 2T=2e9，f 变化 = 2T×Δd，
  ULP(2T×d) = 2T×ULP(d) → Δg/ULP(g) = 2T/(2T) = 1 →
  **始终可分辨**

### 6.6 ULP refine 机制

已有（ulp_refine.cpp）：

```
ordered_double_key: IEEE 754 → 单调 uint64
三阶段:
  1. platform-skip: 2^k 步探测找改进方向
  2. bracket doubling: 沿好方向 2x 步长扩张
  3. cached-boundary binary search: 在 [L,R] 区间二分
depth_progress_signal: 任何阶段发现 depth 改善即抛出终止
```

**改进**：

1. 迁移 StageSAT ordered_bits（严格处理 NaN/负零/Inf）：

```c
uint64_t ordered_bits(double d) {
    uint64_t u; memcpy(&u, &d, 8);
    return (u & (1ULL<<63)) ? ~u : (u ^ (1ULL<<63));
}
```

2. 扩展 k_max_bracket_step：

```
当前: k_max_bracket_step = 1 << 20 ≈ 1e6 ULP
建议: k_max_bracket_step = 1 << 40 ≈ 1e12 ULP
原因: fdlibm 整数比较最大距离 ~2e9，ULP(1e9)≈2.2e-7，
      跨越需要 ~1e16 ULP——当前 1e6 远不足
```

### 6.7 求解器与 StageSAT 三阶段的对应

| StageSAT | 我们 |
|------|------|
| S1 投影辅助平方距离 | basinhopping + Huber g(d)（实数空间粗搜）|
| S2 ULP² 目标 | ULP refine（位空间精修）|
| S3 n-ULP 格点离散 | bracket doubling + binary search |
| 阶段切换阈值 round2_activate=0.7 | is_r1_bad（0.7×niter 无改善）|
| 阶段切换 = 重启 | **Dual-Regime Brent = 不重启**（C4 改进）|

---

## 7. 分支感知扰动（Implementation）

### 7.1 三层扰动策略

```
Layer A: 分支解析（REDQUEEN 式）
  常量等值比较 → 直接注入候选值
  范围比较 → 范围内采样
  多选一比较 → 逐个尝试
  → ~40% 分支零阶解出

Layer B: 前置评估（C1）
  参数纯分支 → 字节码 → ~10μs → 虚拟深度
  → ~40% 分支廉价解出

Layer C: 参数子集 basinhopping+Powell
  剩余 ~20% → affected_params 限定维度 → 昂贵求解
```

### 7.2 affected_params

编译时预计算（insert_cover_pass.cpp）：

```
for each CmpInst b:
    affected_params(b) = {i | param_i ∈ use-def-chain(b)}
```

运行时 basinhopping 扰动：

```
for i in 0..dim-1:
    if i not in affected_params(current_target_branch):
        freeze x[i]
    else:
        x[i] += uniform(-mag_step, mag_step)
```

### 7.3 basinhopping 步长量级感知

```
mag_step = max(300, |x[i]| × 0.01)   # 正常模式
mag_step = |x[i]| × 1.0              # 退化模式（is_r1_bad）
```

---

## 8. Thompson 采样目标选择（Implementation）

### 8.1 已有

decision_selector.cpp 的 compute_priority_value：

```
priority = progress_ratio / (1 - progress_ratio) / top1_score
         / (failure_count^4 + 1)
```

### 8.2 升级

```
attempts(target) += 1
progress(target) += 1 if depth_gap improved
θ ~ Beta(1 + progress, 1 + attempts - progress)
θ_prior = 1 / (1 + depth(target) × difficulty(target))
select argmax(θ × θ_prior)
```

消融：保留旧公式作 baseline。

---

## 9. 实施路线

### 9.1 阶段 0：阻塞性验证（1-2 天）

- D1: SV-Benchmarks Floats 的 P(f) 均值 ≥ 60%
- D5: -fno-math-errno 不改变覆盖率
- D6: mem2reg 不破坏插桩正确性

### 9.2 阶段 1：C1 核心实施（2-3 周）

1. CMakeLists.txt: 加 flag + pass 前缀
2. insert_cover_pass.cpp: 两层纯度分析 + 字节码 + 常量提取 +
   affected_params
3. pen_runtime.cpp: 字节码解释器 + evaluate_front_branches
4. compute_current_target_score: Huber g(d) + virtual depth
5. Dual-Regime Brent: line_search.cpp 双线历史 + regime 切换

### 9.3 阶段 2：C2+C3 实施（1-2 周）

1. input_generator.cpp: 常量注入字典 + 桶初始权重配置（含
   B3-B5 提升、B8-B11 降权）
2. basinhopping.cpp: 量级感知 stepsize + is_r1_bad 退化 +
   DARWIN ES 桶概率更新 + KDE 桶内密度
3. leaf_thresholds_state.cpp: 双向配比公式
4. ulp_refine.cpp: k_max_bracket 扩展到 1<<40 + ordered_bits

### 9.4 阶段 3：完善 + 评估（1 周）

1. 分支解析层（REDQUEEN 式常量注入）
2. decision_selector.cpp: Thompson 采样
3. SV-Benchmarks + FP-Bench + 67 benchmark 全量评估

---

## 10. 实验设计

### 10.1 主实验

在 SV-Benchmarks Floats（96+ 程序）+ FP-Bench（30）上对比：
- baseline: 当前系统
- our full: C1+C2+C3+C4
- JFS（开源 FSE'19）
- KLEE（开源）
- ConcoLLMIC（若可复现）

指标：branch coverage / time-to-first-coverage / 总覆盖率

### 10.2 消融

| 配置 | 移除/替换 |
|------|------|
| full | — |
| -C1 | 前置评估 |
| -C2 | 能力匹配（固定原分布） |
| -C3 | 固定 50/50 配比 |
| -C4（重启替代） | Dual-Regime Brent 改为字典序重启 |
| -C4（归一化替代） | Dual-Regime Brent 改为纯归一化加法 |
| -C2 KDE | 去掉 KDE 桶内密度集中 |
| -C2 ES | 去掉 DARWIN ES 桶概率更新（固定初始权重不自适应）|
| -C2 常量 | 去掉编译时常量提取与桶初始权重提升 |
| -Thompson | 替回旧 compute_priority_value |

### 10.3 P(f) 测量

SV-Benchmarks Floats 每个程序的参数纯度比例
（第一层 + 第二层分别统计 / 加 flag 前后对比）

### 10.4 能力域测量

wasted mass 比例（当前 vs C2 调整后）
d/(1+d) vs d² vs Huber 的覆盖率对比

---

## 11. 风险验证

| 编号 | 确认项 | 失败后果 | 阻塞 |
|:---:|------|------|:---:|
| D1 | SV-Benchmarks P(f) 均值 ≥60% | 核心数字被驳倒 | ✓ |
| D2 | front-eval 无精确先例 | C1 novelty 失败 | ✓ |
| D3 | JFS 可复现 | 缺直接基线 | |
| D4 | Huber 比 d/(1+d) 覆盖率高 | 精度悬崖故事弱化 | |
| D5 | -fno-math-errno 不改覆盖率 | 部分程序需查因 | ✓ |
| D6 | mem2reg 不破坏插桩 | 需调整 pass 顺序 | ✓ |
| D7 | StageSAT/Grater 可跑 | 无优化器系基线 | |

阻塞性验证（D1+D5+D6）1-2 天完成后决定是否全面实施。

---

## 12. 相关工作定位

与先验工作的关键差异：
- JFS (FSE'19) try-all 仍需执行整个约束程序
- JIGSAW (S&P'22) JIT 纯约束但 concolic 动态收集
- MEUZZ (RAID'20) 学习代理需训练标签
- Optimuzz (PLDI'25) def-use 靶向但不按分支类型分类
- Driller (NDSS'16) 故障触发只看生成器一侧
- QSYM (USENIX'18) 固定 15/85 比例
- EcoFuzz (USENIX'20) 种子层 MAB 而非阶段层
- REDQUEEN (NDSS'19) 常量注入但仅整数对应
- SBST 标准公式 (Wegener ISSTA'01, Baresel GECCO'02,
  McMinn STVR'04) approach_level + normalize(distance)
  等价字典序但对大距离梯度饱和
- Emmerich 2026 形式证明层级标量化在层切换处不连续——
  我们的 Dual-Regime Brent 用双线公式切换规避此不连续
- DARWIN (NDSS'23) ES 自适应变异操作概率——我们迁移到
  IEEE 754 桶概率
- ShapFuzz (NDSS'24) Shapley + LinUCB 字节级选择——我们
  不采用其机制（数值范围决定质量而非字节位置），但引用
  区分定位
- Finch (arXiv'23) "不同分支需不同 hot-bytes"——我们迁移
  思想但用 ES + KDE 而非 NN 实现
- Luo & Qian 2009 (KEDA) / Soloviev et al. IEEE TEVC 2023
  (SPEDA) — KDE-EDA 连续密度自适应 30 年先例——我们迁移
  到 fuzzing/testing 的 IEEE 754 输入域（首次实例化）

我们的前置评估：不需执行、不需训练、零误差——偏求值经典
PL 思想在 fuzzing 测度上的新落地。专项检索：跨域嫁接尚属
空白。

我们的 Dual-Regime Brent：双公式互补处理不同景观区域、
双线历史并行维护不重启——专项检索无先例。

---

## 13. 字节码指令集（完整）

```
加载：OP_LOAD_PARAM(idx), OP_LOAD_CONST(idx),
      OP_LOAD_CONST_INT(idx)
浮点：OP_FADD/FSUB/FMUL/FDIV/FABS/FNEG
整数：OP_IADD/ISUB/IMUL/IAND/IOR/IXOR/ISHL/ILSHR/IASHR
位重解释：OP_FPTOUI/UITOFP/EXTRACT_HI/EXTRACT_LO/COMBINE_HILO
比较：OP_ICMP_EQ..SLE, OP_FCMP_OEQ..OLE
```

42 条指令。EXTRACT_HI/EXTRACT_LO 用于 fdlibm __HI/__LO 宏
（double 位模式取高/低 32 位视为 int32），非普通类型转换。

---

## 14. front_eval.bin 文件结构

```
struct front_eval_header {
    uint32_t param_count;
    uint32_t const_count;
    uint32_t branch_count;
    uint32_t max_branch_id;
};
struct double_const { uint64_t bits; };
struct front_eval_branch {
    uint32_t br_id;
    uint32_t node_true;
    uint32_t node_false;
    uint32_t eval_order;   // 1=第一层, 2+=第二层
    uint32_t bytecode_offset;
    uint32_t bytecode_len;
};
uint8_t bytecode_pool[];
```

node_true/node_false 直接嵌入避免运行时查表。
eval_order 第二层按拓扑依赖序排列。
常量池存 uint64_t bits 保持 IEEE 位精确。