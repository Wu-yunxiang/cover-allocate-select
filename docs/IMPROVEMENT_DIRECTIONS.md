# 改进方向全景分析

基于 20 篇参考论文的创新方案，结合本项目各模块的具体设
计和实现，梳理出所有可能有价值的改进方向。按项目模块组
织，每条标注来源论文编号和具体代码位置。

---

## 模块一：优化器 Kernel（basinhopping + Powell）

### 1.1 退层目标表达式：d/(1+d) → d² 或混合公式

**来源论文**: [1]StageSAT S2 阶段用 d²_ULP 替换实数距离；
[3]Evoif 调和均值聚合；[10]FIzzer 的 branching function |f(x)|

**当前实现**: `pen_runtime.cpp` 的 `compute_current_target_score`
返回 `depth_gap + raw_distance / (1.0 + raw_distance)`。
d/(1+d) 在大距离时饱和 → 梯度趋零 → Powell 在 1e16+ 量级
失明。

**具体改进**:

方向 A（StageSAT 路线）——分阶段切换目标函数。浅层未退层时
用 d²（梯度 = 2d 线性增长），退层后切换为 d/(1+d) 保深度优
先。切换时机用 `is_r1_bad` 类似机制：best_R 长时间不降时
切换。代码位置在 `pen_runtime.cpp:compute_current_target_score`
和 `optimizer.cpp` 的 objective lambda。风险：d² 在 1e15 处
= 1e30，但 kernel 测试证明 Powell 仍能工作（bracket 扩展
~72 次可达目标距离）。

方向 B（Evoif 路线）——多前置分支的 raw_distance 用调和均值
聚合 `k/Σ(1/dᵢ)` 替代当前的单分支距离。当前只取"最深未满
足分支"的距离——多个同级未满足分支只有第一个被计入。代码
位置在 `compute_current_target_score` 中遍历 ancestor 链的
逻辑。好处：偏好最近分支但保持对所有距离敏感，避免局部最
优。

方向 C（FIzzer 路线）——branching function 直接用
`|(double)l - (double)r|` 而不做归一化。depth_gap 用大权重
W 隔离：`score = depth_gap × W + raw_distance`，W = 1e6 确保
深度优先。

**建议**: 优先尝试方向 A——StageSAT 的三阶段设计已被 PLDI
2026 验证，与我们的 ULP refine 模块天然衔接。

---

### 1.2 自适应步长：量级感知 stepsize

**来源论文**: [10]FIzzer 指数扩展采样区间；[1]StageSAT 三阶
段切换

**当前实现**: `options.h` 固定 `basinhopping_stepsize = 300.0`。
在 1e16 处 300 < ULP(1e16) = 2.0 → 扰动低于精度 → 无效；
在 0.01 处 300 >> 值 → 过度跳跃 → 随机到无意义区域。

**具体改进**: stepsize 按当前点量级自适应缩放：

```
effective_stepsize = max(300.0, |current_value| × 0.01)
```

在 B7-B8 范围（1e9-1e18）stepsize 扩大到当前值的 1%。
Bracket 初始宽度与 ULP 匹配 → Brent 可检测到函数变化。

FIzzer 的具体方案是按指数扩展采样区间：浮点用指数 q=119/115
控制，随调用预算 k 接近上限 K 逐步扩大搜索范围。我们可简化
为：每轮根据当前 candidate_input 各维度的绝对值动态调整
stepsize——大值维度用大步长，小值维度用小步长。

**代码位置**: `basinhopping.cpp` 的
`random_displacement::operator()` 中，扰动前检查每个坐标的
绝对值并调整 stepsize。

---

### 1.3 basinhopping 三阶段改造

**来源论文**: [1]StageSAT 的 square→ULP→discrete 三阶段设计

**当前实现**: `optimizer.cpp` 已有 basinhopping→ULP refine→
重投循环，但 ULP refine 是 basinhopping 结束后的独立后处理，
不参与 basinhopping 内部迭代。

**具体改进**: 将三阶段嵌入单个 basinhopping 的 nStartOver
循环中：

- Stage 1（每一轮前 70%）: basinhopping + d² 目标，快速粗搜
  索
- Stage 2（70%-90% 且 R1 不够好时）: 切换目标为 ULP 距离的
  平方 d²_ULP，basinhopping 继续搜索——ULP 度量在任意量级
  有效，不惧精度悬崖
- Stage 3（90% 后或 R2 收敛后）: n-ULP 格点离散精修
  （`ulp_refine.cpp` 提升为独立阶段调用）

参考 StageSAT 的 `round2_activate=0.7` 机制——70% 轮次后
仍未收敛才启 R2，90% 后强制 R3。

**代码位置**: `optimizer.cpp:run()` 的主循环结构 +
`ulp_refine.cpp` 的调用时机。

---

## 模块二：前置可评估分支分析

### 2.1 JIGSAW 式"纯函数"验证与字节码去重

**来源论文**: [2]JIGSAW 的核心洞察——路径约束是纯无分支函
数，可 JIT 编译极速求值；AST 归一化缓存 99.9% 命中率

**当前方案**: `FRONT_EVALUABLE_BRANCH_DESIGN.md` 已设计两
层 use-def 纯度分析 + 字节码解释器。JIGSAW 的工作在概念上
验证了"能从参数纯计算的约束可以前置"这一方向的正确性。

**具体改进**: JIGSAW 的 AST 归一化缓存可用于我们的字节码池
去重——不同分支可能共享相同的计算子表达式（如 fdlibm 中
`ix = hx & 0x7fffffff` 被多个分支重复使用），去重后字节码
池可缩小 50%+。

具体实现：在 `insert_cover_pass.cpp` 中对每个 CmpInst 构建
子 DAG 时，先对子 DAG 做结构哈希——如果两个分支的子 DAG
有公共前缀（如都从 `__HI(x)` → `& 0x7fffffff` 开始），
共享前缀只序列化一次，存入公共池，后续分支引用偏移。

**代码位置**: `insert_cover_pass.cpp` 中的字节码序列化逻辑。

---

### 2.2 Selective Concolic 的 MDP 约束划分

**来源论文**: [8]Selective Concolic Testing 的 MDP 建模 +
SVM 超时预测

**当前方案**: 两层静态判定——第一层无 PHI 直接标记，第二层
PHI 穿透。

**具体改进**: 用 MDP 框架形式化"何时用前置评估（低成本）vs
何时依赖执行（高成本但精确）"的决策。对于前置评估后仍无法
判定（第二层 PHI 未穿透）的分支，按约束复杂度预测分支的
优化难度——简单的（参数直接比较）给前置，复杂的（含
calls/loads）给执行。

SVM 预测可简化为特征打分：提取 CmpInst 的特征（operand
深度、指令类型、是否含 call、是否含 phi），按历史数据预测
"这个分支的 basinhopping 需要多少迭代才能翻转"——用于目
标选择策略中估计各目标的求解成本。

**代码位置**: `pen_runtime.cpp` 的目标选择逻辑 +
`worker_process.cpp` 的任务队列。

---

### 2.3 ordered_bits ULP 距离映射

**来源论文**: [1]StageSAT 的 `ordered_bits` 函数

**当前实现**: `ulp_refine.cpp` 已有 ULP 步进，但距离度量可
能不精确——对负数、次正规数的处理未严格保证单调性。

**具体改进**: 用 `ordered_bits`（将 IEEE 754 位模式映射为
单调 unsigned integer）替换现有 ULP 距离计算。具体做法：

```c
uint64_t ordered_bits(double d) {
    uint64_t u;
    memcpy(&u, &d, 8);
    return (u & (1ULL << 63)) ? ~u : (u ^ (1ULL << 63));
}
```

负数位取反、正数翻转符号位，使全范围内的浮点距离 = 位差。
在任意量级（含负数、次正规数、零）均一致，保证 ULP 步进
方向的正确性。

**代码位置**: `ulp_refine.cpp` 中的距离计算函数。

---

## 模块三：输入生成器（12 桶马氏链采样器）

### 3.1 位模式多样性增强

**来源论文**: [9]JFSAMPLER 的 Diversity Encoding +
Sampling Mutator

**当前实现**: `input_generator.cpp` 的 5 种尾数策略覆盖了
边界值、DoS 模式、bit-flip、单比特——已在 B1-B7 各桶有不
同权重。但连续生成的输入缺乏"与前值位差异"约束——可
能重复产生相似位模式。

**具体改进**: JFSAMPLER 的"位级差异奖励"可在尾数策略中增
加——对同一桶内连续生成的输入，刻意使尾数位模式与前一个
不同。具体做法：记录前一个生成的值的尾数，新尾数通过
XOR/OR 组合（取前值高位 + 新随机低位）产生——保证位模式
多样性而非仅量级多样性。

**代码位置**: `input_generator.cpp` 的 `next_float64()` 尾
数策略选择处——增加"与前值位差异"检查。

---

### 3.2 公式常量提取为种子

**来源论文**: [6]JFS 的 smart seeds（从公式中提取常量值作
为种子）

**当前实现**: 字典桶（B3-B10）含预定义的数学/边界常量
（如 1.0、0.5、32767.0 等），但不包含各 benchmark 目标函
数中出现的特定常量。nmea 所需的 36.0、71.0、42.0 不在任
何字典桶中——生成器永远不会直接产生这些值。

**具体改进**: 在编译时从目标函数的 LLVM IR 中提取所有
ConstantFP 值，写入输入生成器的种子池。生成器在采样时以
一定概率直接使用这些常量——使产生"刚好等于目标函数中某
个比较值"的输入概率显著提升。

参考 JFS 的 smart seeds 设计：NaN（所有位模式）、±Inf、±0、
公式中的常量值四类种子。我们已覆盖前三类（12 桶）和第四
类（字典桶），但第四类是静态预定义而非从目标函数动态提取。

**代码位置**: `insert_cover_pass.cpp` 提取常量 → 写入生成
器配置 → `input_generator.cpp` 字典桶动态扩充。

---

### 3.3 按比较类型定制距离公式

**来源论文**: [10]FOMT-H 的约束违反度按谓词类型区分

**当前实现**: `pen_runtime.cpp:compute_distance` 对 == 用
`|lhs - rhs|`，对 `<` 用 `max(0, lhs - rhs + ε)`，对 `<=`
用 `max(0, lhs - rhs)`——已有类型区分但不够精细。

**具体改进**: 对等号比较增加 Hamming 距离（位差异计数）作
为辅助信号——两个浮点数数值接近但位模式差异很大时，位差异
更能反映"翻转难度"。例如 1.0 和 `1.0 + 2^-52` 数值差仅
2.2e-16 但位差为 1（仅最低位不同）；而 1.0 和
`1.0 + 1e-8` 数值差 1e-8 但位差可能上千。Powell 数值搜索
看的是数值差，但实际翻转看的是位翻——位差异更能指导 ULP
refine 方向。

可作为 raw_distance 的二次项：`raw_distance =
|lhs-rhs| + α × hamming_bits(lhs, rhs)`，α 取较小值如
1e-6 确保数值差仍主导。

**代码位置**: `compute_distance` 中对 `kFcmpOeq`/
`kFcmpUeq` 类型增加位差异计算。

---

## 模块四：并发架构

### 4.1 微服务分解 + Output Cache

**来源论文**: [4]µFUZZ 的四微服务架构

**当前实现**: `worker_process.cpp` 的 worker 独立运行，共享
`shared_state.cpp` 的覆盖位图——串行同步模型。I/O 阻塞
（fork+exec 目标函数）期间优化器空闲等待。

**具体改进**: 将每个 worker 的"输入生成 → basinhopping优化 →
执行 → 反馈"四步解耦为四个并发服务：

- 语料管理：维护已评估输入池 + 最优解
- 输入生成：12 桶采样器 + basinhopping 扰动
- 测试执行：目标函数执行 + __pen 覆盖
- 反馈收集：score 计算 + depth_gap 统计

Output cache 解耦：优化器产出的优化后输入点放入队列，执行器
按需消费——执行阻塞期间优化器继续处理下一轮 basinhopping。
µFUZZ 实测此设计可多发现 24% 的新边。

**代码位置**: `worker_process.cpp` 重构为四服务模型 +
`shared_state.cpp` 改为分区管理。

---

### 4.2 两级状态分区

**来源论文**: [4]µFUZZ 两级状态分区；[18]DynamiQ 的图分区

**当前实现**: 全局覆盖位图 `covered_bitmap` 被所有 worker
共享——写竞争需要锁，随着 worker 数增多锁竞争加剧。

**具体改进**: 覆盖位图按目标叶节点分区——每个 worker 负责一
组目标的覆盖记录，无写竞争。Worker 间只交换"新发现的目标"
消息（读多写少）。µFUZZ 的做法是：全局状态按服务分割（覆盖
位图在反馈收集服务中），每个服务的 worker 处理该服务状态的
唯一分区 → 无同步开销，worker 状态合并 = 简单指针传递。

DynamiQ 的熵权评分可用于分区分配：按"残差覆盖 + 近期增益 +
探索难度 + 控制流树深度"为目标打分，定期（每 2 小时或每 N
轮）重新分配各 worker 的目标子集。

**代码位置**: `shared_state.cpp` 改为按目标分区 + 新增定期
重分区逻辑。

---

## 模块五：目标选择策略

### 5.1 UCB 多臂赌博机调度

**来源论文**: [11]RLTG 的 UCB 调度

**当前实现**: 多目标分配可能是简单轮询或均匀分配——不考虑
目标的"历史成功"。

**具体改进**: 对每个未覆盖叶节点维护历史统计量：

```
attempts[i]  = 该节点的 basinhopping 尝试次数
success[i]   = 历史覆盖率增益均值

UCB[i] = success[i] + C × √(ln(total_attempts) / attempts[i])
```

每轮选 UCB 值最高的节点。尝试少的节点自动获得高 UCB → 探
索新目标；长期未解的节点 UCB 降低 → 资源转移到更有希望的
目标。C 为探索常数，典型值 0.5-2.0。

**代码位置**: `worker_process.cpp` 的目标选择逻辑。

---

### 5.2 跨目标共享前置分支分组

**来源论文**: [7]Lyso 的跨目标直接性

**当前实现**: 每个 worker 独立优化一个目标——不同目标可能
共享前置条件但无法互相利用。例如 nmea 中的 target=37 和
target=36 共享前 5 层祖先——对 target=37 的优化自然推进了
target=36 的 depth_gap，但两个 worker 互不知道。

**具体改进**: 分析叶节点间的共享祖先分支——共享前 N 层祖
先的叶节点归为一组，分配给同一 worker。一个输入同时推进组
内多个目标的 depth_gap → "一石多鸟"。Lyso 实测此设计带
来 12.17x 平均 TTE 加速。

实现方式：在 `instrumentation_state.cpp` 的树结构上做 LCA
（最近公共祖先）分析——两个叶节点的 LCA 越浅，共享的前置
分支越多，归为一组。

**代码位置**: `instrumentation_state.cpp` 的树结构分析 +
`worker_process.cpp` 的目标分组。

---

### 5.3 选择性覆盖过滤

**来源论文**: [20]Optimuzz 的选择性覆盖搜索

**当前实现**: `__pen` 追记所有分支覆盖——包括与当前目标无
关的分支。score 计算时遍历目标祖先链，但覆盖位图中混入了
大量无关分支的覆盖，可能干扰 depth_gap 的精度。

**具体改进**: 为每个目标叶节点，__pen 只计其祖先链上的分支
覆盖——过滤无关分支的覆盖噪声。Optimuzz 实测此设计的消融
数据：无策略 6 bug → +引导搜索 22 bug → 覆盖噪声过滤贡献
约 16 bug。

实现方式：`__pen` 在写入覆盖位图前检查 br_id 是否在当前目
标的祖先集合中。可在编译时为每个叶节点预计算 ancestor
br_id 集合，运行时 O(1) 查表。

**代码位置**: `pen_runtime.cpp:__pen` 增加 ancestor 过滤 +
预计算 ancestor 集合。

---

### 5.4 难度预测 + Seed Density 调度

**来源论文**: [8]Selective Concolic 的 SVM 超时预测；
[7]Lyso 的 seed density schedule

**当前实现**: 所有目标分配等量 basinhopping 资源——不考虑
目标难度差异。

**具体改进**: 提取目标叶节点的静态特征：
- 深度（越深越难）
- 参数数量（越多越难搜索）
- 条件中含的 cmp 类型数（越多约束越复杂）
- 是否含浮点精确比较（== 浮点最难翻转）
- 前置可评估分支占比（越高越容易）

按历史数据预测"这个目标需要多少 basinhopping 迭代才能覆
盖"。难目标降低 basinhopping niter（快速试探后放弃），易
目标增加 niter（深入搜索）。Lyso 的 seed density——对长期
未覆盖的稀有目标增加采样权重，使其获得更多探索机会。

**代码位置**: `worker_process.cpp` 的目标队列管理 +
`optimizer.cpp` 的 niter 动态调整。

---

## 模块六：距离/适应度计算

### 6.1 上下文敏感分支距离

**来源论文**: [3]Evoif 的上下文敏感递归插桩

**当前实现**: `__pen` 记录 `(lhs, rhs, br_id, cmp_id, is_int,
taken_true)`，同一 br_id 在不同调用点/循环迭代中不区分——
距离被相同 br_id 的多次调用混合。

**具体改进**: 对同一 br_id 在不同调用栈上下文中计算不同
branch distance——调用栈 hash 区分调用点。对有辅助函数被
多次调用的 benchmark（如 fdlibm 中 `__kernel_sin` 在不同参
数下被多次调用），精度提升明显。Evoif 实测此设计覆盖率提升
3.2pp（51.1% vs 47.9%）。

实现方式：`__pen` 增加调用栈 hash 参数（由插桩 pass 在每
个调用点计算并传入），覆盖位图增加一个维度——同一 br_id
在不同上下文中占不同的位图 slot。

**代码位置**: `pen_runtime.cpp:__pen` 增加调用栈上下文 +
`compute_distance` 按上下文分别计算 + `insert_cover_pass.cpp`
计算调用栈 hash。

---

### 6.2 递归调和均值聚合

**来源论文**: [3]Evoif 的
`distance(b,t) = k/Σ(1/distance(b,t)ᵢ)`

**当前实现**: 只取"最深未满足祖先"的 branch distance——其
他祖先的距离被忽略。如果有 3 层未满足祖先但各自的距离差异
大（如 d1=0.001, d2=100, d3=1e8），只取 d1 → 优化器误判
score 已接近零。

**具体改进**: 遍历所有未满足祖先，用调和均值聚合所有距离
`d_combined = k/Σ(1/d_i)` 作为 raw_distance。调和均值的性质：

- 最小距离主导（更小的 d_i 使 1/d_i 更大 → 其对总距离的
  贡献最大）
- 所有距离参与（d_i → ∞ 时 1/d_i → 0 但不为零，不会被
  完全忽略）
- 避免局部最优（不会因单一分支零距离导致 score 误判已
  收敛）

k 取所有距离的最大值，确保聚合后的距离不超过最大原始距
离。

**代码位置**: `compute_current_target_score` 的 ancestor
遍历逻辑。

---

## 模块七：编译管线

### 7.1 管线 flag + pass 改进（已确认）

**来源论文**: `FRONT_EVALUABLE_BRANCH_DESIGN.md` §2

```
clang -fno-math-errno -fno-trapping-math → libm 调用变为
  LLVM intrinsic，自带 readnone 属性

opt -passes=mem2reg,function-attrs,insert-cover →
  mem2reg 消去 alloca/store/load 暴露纯运算链
  function-attrs 自动标注自定义函数为 readnone
  insert-cover 在清理后的 IR 上插桩 + 前置分析
```

三条改动均不改变 benchmark 的执行结果和覆盖率。

---

### 7.2 约束求解混合后端

**来源论文**: [8]Selective Concolic 的混合策略（24-50%
约束用 SMT）；[6]FuSeBMCv4 的 BMC+fuzzing 混合

**当前实现**: 纯数值优化器求解 branch distance——无 SMT 求
解器辅助。对"前置评估后仍无法判定"的复杂分支只能靠执行 +
优化器迭代。

**具体改进**: 对前置评估失败的分支（第二层未穿透的 PHI
依赖分支），调用轻量 SMT 求解器（如 Z3 的 QF_FP theory ）
尝试直接求解。JFS 验证了覆盖率引导可替代部分 SMT 求解，但
对于精确等式约束 SMT 更快。

混合比例参考 Selective Concolic 的 24-50%：约 1/4 到 1/2
的复杂约束用 SMT 求解，其余用优化器。需要新增 SMT 后端选
项，在 `optimizer.cpp` 中前置评估失败时回退到 SMT。

**代码位置**: 新增 SMT 后端模块 + `optimizer.cpp` 中前置评
估失败时回退逻辑。

---

## 模块八：退层（depth_gap 平台期）处理

### 8.1 退层 W 衰减机制

**来源论文**: [1]StageSAT 阶段切换思想

**当前实现**: depth_gap 平台期无检测机制——basinhopping 可
能无限重复同一深度无法突破。

**具体改进**: 连续 N 轮 basinhopping 的 depth_gap 无改善
→ 触发退层信号 → W 从 1e6 线性衰减到 0 → score 从
`depth_gap × W + d²` 逐渐变为纯 `d²` → basinhopping 转向
优化 raw_distance → 梯度恢复 → 可能因 raw_distance 的突破
而重新突破 depth_gap（例如某参数被调到精确值使得前置分支
翻转 → depth_gap 减小）。

衰减速率：每轮 W *= 0.9（参考 µFUZZ 的状态更新因子）。当
depth_gap 终于突破时 → W 恢复为 1e6。

**代码位置**: `optimizer.cpp` 的主循环中增加 depth_gap 历史
追踪 + `compute_current_target_score` 中 W 动态权重。

---

### 8.2 死端标记降优先级

**来源论文**: [17]GPS 的死端检测 + 插值

**当前实现**: 所有未覆盖叶节点持续尝试，无"放弃"机制——计
算资源被浪费在不可达或极难目标上。

**具体改进**: 对执行后 depth_gap = max_depth（完全没推进任
何分支——即连第一个前置分支都没满足）的叶节点记录"死端次
数"。死端次数 > 阈值 → 降低该目标的 UCB 优先级 → 资源转移
到更有希望的目标。GPS 实测此设计在 Lock & Key 长路径问题
上从 ~1000 次测试降到单次测试。

区别于完全放弃——目标仍保留在队列中但优先级降低，如果所有
其他目标都覆盖完毕仍可回来再试。

**代码位置**: `worker_process.cpp` 的目标队列管理。

---

## 模块九：增量覆盖率 tier 计分

### 9.1 深度 tier 权重

**来源论文**: [19]FunFuzz 的增量覆盖率缩放

**当前实现**: 所有叶节点覆盖等权——深层难叶节点与浅层易叶
节点同分。优化器没有特别的动力去攻深层。

**具体改进**: 按叶节点深度（target_depth）分 tier：
- 深度 1-3 = 1x 权重
- 深度 4-7 = 2x 权重
- 深度 8+ = 4x 权重

覆盖深层难目标获得更高评分权重 → 优化器在 score 计算中自
然倾向深层 → 资源优先分配给高价值目标。FunFuzz 的增量覆盖
率缩放将此称为"piecewise scaling tiers"——后期"更难"的覆
盖比早期"容易"的覆盖获得更多分。

实现时注意：原 depth_gap 的"深度优先"语义不能被 tier 权重
破坏——tier 权重只影响同 depth_gap 内的 raw_distance 权重，
不影响 depth_gap 自身的整数排序。

**代码位置**: `compute_current_target_score` 的 score 公式
中增加 depth-based 权重。

---

## 模块十：多目标迁移机制

### 10.1 软迁移

**来源论文**: [19]FunFuzz 的软迁移 + 多岛进化

**当前实现**: 各 worker 独立搜索，最优解通过 shared_state
间接共享——但没有"主动推送"机制，worker 间信息滞后。

**具体改进**: 每 N 轮将全局最优 basinhopping 解"迁移"到所
有 worker 作为新的 startPoint——所有 worker 从同一高质量
起点出发但用不同参数（不同 stepsize、不同 niter、不同随机
种子）探索不同方向。

FunFuzz 的"软迁移"区别于"全重置"——不全丢弃已有搜索上下
文，而是把强 worker 的解"注入"弱 worker，弱 worker 的新
起点在当前最优解附近 → 继承已有进展 + 保留各自的探索方向。

**代码位置**: `worker_process.cpp` 增加定期迁移 +
`optimizer.cpp` 的 startPoint 动态注入。

---

## 优先级排序建议

| 优先级 | 改进方向 | 来源论文 | 预估收益 | 实施难度 |
|:---:|------|------|------|:---:|
| P0 | 退层 d² 目标 + W 衰减 | [1][3][10] | 高 | 中 |
| P0 | 自适应步长 | [10] | 高 | 低 |
| P0 | 前置可评估分支分析 | [2][8] | 高 | 高 |
| P1 | UCB 目标选择 | [11] | 中 | 低 |
| P1 | 选择性覆盖过滤 | [20] | 中 | 低 |
| P1 | 调和均值距离聚合 | [3] | 中 | 低 |
| P1 | 公式常量提取为种子 | [6] | 中 | 低 |
| P2 | 跨目标共享前置分组 | [7] | 中 | 中 |
| P2 | 微服务架构 | [4] | 中 | 高 |
| P2 | 上下文敏感距离 | [3] | 中 | 中 |
| P2 | 位模式多样性增强 | [9] | 中 | 中 |
| P2 | 按比较类型定制距离 | [10] | 中 | 中 |
| P2 | ordered_bits ULP 映射 | [1] | 中 | 低 |
| P2 | 三阶段 basinhopping | [1] | 中 | 中 |
| P2 | 难度预测 + Seed Density | [8][7] | 中 | 中 |
| P2 | 退层 W 衰减机制 | [1] | 高 | 中 |
| P2 | 死端标记降优先级 | [17] | 中 | 低 |
| P2 | SMT 混合求解后端 | [8][6] | 低 | 高 |
| P3 | 深度 tier 权重 | [19] | 低 | 低 |
| P3 | 软迁移 | [19] | 低 | 低 |
| P3 | 两级状态分区 | [4][18] | 中 | 高 |
| P3 | 字节码去重 | [2] | 低 | 低 |

---

## 来源论文编号对照

| 编号 | 论文 | 编号 | 论文 |
|:---:|------|:---:|------|
| [1] | StageSAT (PLDI'26) | [11] | RLTG (PLOS ONE'23) |
| [2] | JIGSAW (S&P'22) | [12] | VDFuzz (Sci.Rep.'22) |
| [3] | Evoif (ISSTA'20) | [13] | DIG (arXiv'26) |
| [4] | µFUZZ (USENIX'23) | [14] | SmartShot (FSE'25) |
| [5] | Optimuzz (PLDI'25) | [15] | FIzzer (TechRep'23) |
| [6] | JFS (FSE'19) | [16] | CONCOLLMIC (S&P'26) |
| [7] | Lyso (USENIX'25) | [17] | GPS (OOPSLA'25) |
| [8] | Sel.Concolic (FM'26) | [18] | DynamiQ (arXiv'25) |
| [9] | JFSAMPLER (ICST'25) | [19] | FunFuzz (arXiv'26) |
| [10] | FOMT-H (MDPI'26) | [20] | FuSeBMCv4 (FAC'24) |

详细分析见：
- `docs/REFERENCE_PAPERS_ANALYSIS.md`（8 篇 CCF-A 深度分析）
- `docs/REFERENCE_PAPERS_BRIEF.md`（12 篇简要分析）