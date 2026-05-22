# `input_generator` 与 `optimizer` 接手交接手册

本文面向**可能对本项目毫无背景**、但需要继续推进 `input_generator` 与 `optimizer` 优化工作的模型或工程代理。目标不是只给资料索引，而是让接手者在一次阅读后：

- 明白项目在做什么；
- 建立系统级心智模型；
- 分清当前仓库状态、历史有效经验、历史潜力观察三者的边界；
- 知道接下来应优先读什么、做什么、如何评测；
- 在不丢失已有经验的前提下，保持思路开放，继续思考更好的 generator / optimizer 策略。

这份文档记录的是**高价值经验、证据和建议路径**，不是“唯一正确路线”。如果后续接手者在充分理解已有证据后提出了更好的统一方案，应当鼓励探索，而不是被旧方案锁死。

---

## 1. 项目是什么

这个项目把“**数值输入驱动的覆盖优化**”拆成一条完整流水线：

1. **instrumentation**
   - 在目标函数内部对条件分支进行插桩；
   - 运行时把每次比较映射成可计算的“当前 blocker 状态”与“distance 信息”。
2. **shared coverage/state**
   - 多进程共享全局覆盖状态、叶节点首次发现顺序、target history、时间片计划等；
   - 这部分必须保证**真实正确**，最终 summary 不能依赖近似推断。
3. **input generation**
   - 提供结构化初始样本分布；
   - 决定随机探索一开始能否进入“有希望的路径区域”。
4. **task scheduling / selection**
   - 把时间预算分配给 generate / guided / self-iterate；
   - 决定 optimizer 能看到哪些局部样本。
5. **local optimization**
   - 对已经接近目标的样本做局部数值修正；
   - 历史上主要围绕 basinhopping + Powell + post-polish 展开。

后续主线重点放在：

- `input_generator`
- `optimizer`

原因很简单：

- generator 决定“我们能否高概率进入有效路径区”；
- optimizer 决定“接近目标后能否跨过最后几个困难 blocker”；
- 其它模块很重要，但目前不是覆盖上限继续提升的主瓶颈。

---

## 2. 当前仓库处于什么状态

当前仓库路径：

- `/home/wuyunxiang/cover-allocate-select`

当前仓库应理解为：

- 已经包含了一些**正确性和工程性修正**；
- 但 **`input_generator` 与 `optimizer` 仍处于“优化工作尚未完整重建”的状态**；
- 当前源码里的 generator/optimizer，**不是历史上最有潜力的版本**；
- 历史上较有效或较有潜力的设计与实现，已经被单独保存在外部归档。

最重要的边界：

### 当前仓库源码回答的是

> 现在仓库里真实在跑的是什么。

### 外部归档与历史快照回答的是

> 过去哪些设计和实现线索是高价值的，哪些结果证明过方向有效，哪些失败值得记住。

因此，后续接手时必须始终区分：

1. **当前真实实现**
2. **历史有效经验**
3. **历史最高上限 / 潜力观察**

不能把它们混成一个口径。

当前 generator 入口：

- `/home/wuyunxiang/cover-allocate-select/include/process/components/input_generator.h`
- `/home/wuyunxiang/cover-allocate-select/src/process/components/input_generator.cpp`

当前 optimizer 入口：

- `/home/wuyunxiang/cover-allocate-select/include/process/components/optimizer/optimizer.h`
- `/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/optimizer.cpp`
- `/home/wuyunxiang/cover-allocate-select/include/process/components/optimizer/kernel/options.h`
- `/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/kernel/powell.cpp`

从这几个文件就能看出：

- 当前 `input_generator` 还是一个比较基础的 bit-level float sampler；
- 当前 `optimizer` 还是 baseline 级的 basinhopping + Powell，只有基础 deadline、coverage update、timing 语义等工程修正；
- 历史上更复杂的 `themed_v1` 和重度 optimizer 并不在当前主线源码里。

---

## 3. 系统级理解：什么是“近似建模”，什么必须“真实正确”

这是整个项目最容易被误解的地方。

### 可以接受近似建模的部分

- `insert_pass` 构造出来的静态 branch/leaf 关系树
- 某些 leaf ancestry 近似
- optimizer 看到的 blocker 组织方式
- generator 对“哪些模式更可能有效”的启发式建模

这些部分的目标是：

> 为搜索提供有用语义，而不是对真实运行做形式化完美还原。

尤其是静态森林语义：

- 对绝大多数普通嵌套 `if`，可以很好建模；
- 对少量 join/multi-parent 情况，会出现近似；
- 这种近似**对优化器是否有帮助**，比它是否完美拟合 CFG 更重要。

### 绝不能作弊或过度推断的部分

- shared 里的真实 node 覆盖状态
- shared 里的最终 `covered_all_count`
- 最终 coverage summary

这部分必须满足：

> 只依据真实执行写入 shared 的 node 覆盖来统计，不能靠 leaf 静态祖先闭包去猜。

一个已经验证过的重要经验是：

- 用 leaf 的静态祖先闭包去“同步整条链”
  - 会让本地 runtime 的 `covered_node_flags` 提前抬高；
  - 然后 suppress 掉后续真实 node 发现；
  - 在并发下会制造 `39/40` 这类假性缺口。

因此系统边界应该固定为：

- **优化语义可以近似**
- **真实 coverage 同步必须严格**

这个边界以后不要再打破。

---

## 4. `input_generator` 交接

### 4.1 当前仓库里的真实状态

当前 generator 是一个基础的 float64 采样器，核心文件：

- `/home/wuyunxiang/cover-allocate-select/include/process/components/input_generator.h`
- `/home/wuyunxiang/cover-allocate-select/src/process/components/input_generator.cpp`

当前机制大意是：

- 先批量填充 `float_pool`
- 再按参数个数取连续切片作为输入 tuple
- 标量采样会覆盖：
  - zero
  - tiny/regular subnormal
  - infinity
  - nan
  - 各种 exponent/mantissa 组合

这是一个**通用 baseline**，但不是历史上最强的 generator。

### 4.2 历史上被证明有效的 generator 思路

真正应当重点继承的是历史 `themed_v1`，主参考：

- `/home/wuyunxiang/project_memory/cover-allocate-select/input_generator_strategy_memory_20260520.md`

这份备忘里最值得保留的核心结论是：

#### 1. `themed_v1` 的本质不是“某几个特殊值比例调参”

它真正做的是：

- **结构化 tuple sampling**
- 而不是单个标量独立瞎采样

#### 2. 必须保留 “fresh independent tuple sampling”

历史有效版本不是围绕少数种子做局部游走，而是不断产生新的独立 tuple。  
这件事对避免搜索陷入单一局部区域非常重要。

#### 3. 必须保留 tuple 组织层

也就是：

- 先决定当前 tuple 的 theme
- 再决定局部 bias / overlay / exact 机会
- 不是每一维孤立随机

#### 4. 必须保留 exact / nudged exact

这是历史上 generator 相比纯随机 baseline 最有价值的能力之一。

它的意义在于：

- 能更高概率命中：
  - 精确整数
  - 边界点
  - 一侧轻微偏移的边界点

这对许多 local-boundary / exact-value benchmark 很关键。

### 4.3 `themed_v1` 的 5 类标量 theme

按历史备忘，大致是：

- wide ordinary finite
- near_zero_boundary
- large_scale_finite
- infinity
- nan

这些不是最终一定要照抄的“圣经枚举”，但它们体现了一个重要原则：

> 不同数值结构需要被显式覆盖，而不是只靠一个统一分布赌出来。

### 4.4 `themed_v1` 的优点

历史上它相对 baseline 的明显优势主要来自：

1. **结构化种子分布**
   - 不是所有维度一视同仁乱采。
2. **特殊值与边界值命中能力更强**
   - 尤其是 0、subnormal、`±inf`、`NaN`、exact/nudged exact。
3. **tuple 层有弱结构**
   - 多维组合更贴近真实 tricky paths。
4. **仍保持通用性**
   - 不是写死到某几个 benchmark 的定制表。

### 4.5 `themed_v1` 没解决什么

它无法单独解决：

- 深层 blocker 的最后几步跨越
- 需要局部连续数值修正的 case
- 路径已经接近但差 1 ULP / 一个 exact value 的情况

这些就是 optimizer 需要接手的部分。

### 4.6 `themed_v1` 的局限

1. 容易被误解成“只是加更多花样值”
   - 这其实低估了它最重要的 tuple 组织层价值。
2. 不是所有 benchmark 都能仅靠 generator 打穿
3. 它仍然包含启发式
   - 不是从第一性原理自动学出来的最优分布

### 4.7 对未来开放方向的提示

后续接手者不应只想着“把 `themed_v1` 原样恢复”，还应主动思考：

- 能否构造比 `themed_v1` 更统一、更少手工启发、但更强的 structured generator？
- 能否把 exact / nudged exact、theme、overlay 重新统一成一个更干净的参数化采样框架？
- 能否在不失去通用性的前提下，提高对 benchmark-specific 结构的适配度？

### 4.8 结论

后续 generator 的建议态度是：

- **先恢复 `themed_v1` 的核心思想**
- 但不要把它当成终点
- 应把它看成：
  - 已证明有效的高质量基线
  - 而不是不可改动的终版方案

---

## 5. `optimizer` 交接

### 5.1 当前仓库里的真实状态

当前 optimizer 主入口：

- `/home/wuyunxiang/cover-allocate-select/include/process/components/optimizer/optimizer.h`
- `/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/optimizer.cpp`

当前 kernel 入口：

- `/home/wuyunxiang/cover-allocate-select/include/process/components/optimizer/kernel/options.h`
- `/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/kernel/powell.cpp`

当前真实状态大意是：

- 仍是 `basinhopping + Powell` 主体；
- 目标值还是 scalar `score`；
- 已有一些 deadline / shared coverage / timing 语义修正；
- 但历史上更复杂的 diagnostics、compare snapshot、post-polish 重构、C3 探索等，并不在当前主线里完整保留。

### 5.2 历史上 optimizer 的有效经验主来源

最重要的参考：

- `/home/wuyunxiang/project_memory/cover-allocate-select/optimizer_strategy_memory_20260520.md`
- `/home/wuyunxiang/project_memory/cover-allocate-select/c3_regression_and_potential_notes_20260521.md`
- `/home/wuyunxiang/project_memory/cover-allocate-select/HEAD_REBUILD_REFERENCE_20260521.md`

### 5.3 历史 optimizer 的演化主线

历史上真正有价值的演化，不是“多加几个候选值”，而是这条链：

1. **kernel**
   - `basinhopping + Powell`
   - 加了少量保守参数修正
2. **diagnostics**
   - 记录 blocker、raw distance、branch compare 状态
3. **compare snapshot**
   - 保存 `lhs/rhs/cmp_id/is_int/taken_true`
4. **local polish**
   - 尝试围绕当前 blocker 做局部数值修正

真正的教训是：

> optimizer 的价值，不只是“跑一个局部优化器”，  
> 而是让系统能看清自己现在到底卡在什么 blocker 上，再围绕那个 blocker 做局部推进。

### 5.4 历史上被证明有效的理解

#### 1. 不要回到旧的混合候选族思路

历史上“加很多离散候选族”并不是更好的主线。  
后续更应围绕：

- 更好的局部搜索表示
- 更低失真的 progress comparison
- 更强的 blocker 感知

展开。

#### 2. `score` 语义不能太粗

压缩 `score` 对系统兼容性有帮助，但它不是最好的真正进度表达。  
后续应该朝：

- 更低失真的 tuple/progress 表达

去走。

#### 3. diagnostics 和 blocker snapshot 非常重要

没有这些信息，后面所有 optimizer 改进都会陷入“盲调”。

#### 4. local search 是必要的

许多 benchmark 靠 generator 接近目标后，最后一步仍需要局部数值修正。

### 5.5 历史上暴露出的主要问题

#### 1. 不稳定

heavy optimizer 历史版本在某些 benchmark 上能冲出高点，但：

- 单 benchmark 与全量评测集之间并不稳定
- process-count、路径竞争、局部平台都会影响结果

#### 2. 回归

优化策略一变，部分 benchmark 反而会下降。  
这说明 optimizer 的改动必须始终配合回归小集验证。

#### 3. 效率问题

heavy optimizer 不适合拿来当成熟效率结果汇报。  
它更适合被描述成：

- 设计探索
- 潜力验证

而不是：

- 产线级最终实现

#### 4. 语义错误风险

历史上最大的坑之一，不是某个数值技巧弱，而是：

> 把近似建模和真实 coverage 同步混在一起。

这点以后必须避免。

### 5.6 当前值得保留的 optimizer 核心理解

1. local optimization 必须围绕当前 blocker 展开
2. diagnostics / blocker snapshot 值得优先恢复
3. progress comparison 不能只靠压缩 score
4. kernel 和 post-polish 应分层理解
5. 当前 heavy optimizer 应被视为：
   - 设计经验来源
   - 潜力来源
   - 而不是成熟成品

### 5.7 当前不应直接照搬的思路

1. 盲目扩候选族
2. 只靠压缩 score 决定一切
3. 把静态 leaf 链拿来推断真实 shared node 覆盖
4. 把 heavy optimizer 的耗时和稳定性包装成成熟结果

### 5.8 对未来开放方向的提示

后续接手者应当积极继续思考：

- 是否存在比历史 ULP 精修更自然的局部搜索框架？
- 是否存在更低失真的 progress comparison / objective 表达？
- 是否存在比当前 basinhopping + Powell 更适合本问题的 kernel 结构？
- kernel 与 post-polish 的边界能否划得更清晰？
- 是否能更统一地处理：
  - local-boundary
  - exact-value
  - nonlocal
  - path-conflicting

### 5.9 结论

后续 optimizer 的建议态度是：

- 先继承历史上已经验证有价值的理解与基础设施；
- 再谨慎重建主体；
- 不把历史 heavy 版本当作应被机械复刻的最终版本；
- 鼓励提出新的、更统一的优化框架。

---

## 6. 关键 benchmark 与问题类型地图

接手者不要把 benchmark 仅仅看成“某个名字和一个覆盖率数字”，而应先理解它属于哪种问题类型。

### 6.1 `local-boundary`

含义：

- 已经非常接近目标
- blocker 更像一个局部边界
- 最后几步需要高精度局部搜索

更偏向：

- optimizer 问题

### 6.2 `exact-value`

含义：

- 需要精确打到某个值或一个极窄邻域
- 例如精确 `42.0`、精确边界等

更偏向：

- generator 与 optimizer 共同问题

### 6.3 `nonlocal`

含义：

- 当前最早 blocker 看起来贴边
- 但真正解决它还需要更深层路径配合
- 不是“再跨 1 ULP 就结束”

更偏向：

- kernel / 全局搜索 + 局部搜索协同问题

### 6.4 `path-conflicting`

含义：

- 一个 blocker 单独看像可跨
- 但一旦跨了，会破坏前面的 guarding path

更偏向：

- reachability / path semantics 问题
- 不应简单归因给局部 polish

### 6.5 `likely unreachable`

含义：

- 从源码和已知路径分析看，很可能结构上不可达或 host-rounding locked

更偏向：

- reachability 判定问题
- 不应继续当作 optimizer 欠账

### 6.6 为什么这个问题分类重要

因为它直接决定：

- 应先怪 generator 还是 optimizer
- 应该继续做局部精修还是先做可达性分析
- 结果汇报时应该归为：
  - 稳定欠账
  - 潜力
  - 还是不该继续追的目标

这一套分类是理解框架，不是死规则。  
后续接手者如果提出更合理的 taxonomy，应当欢迎。

---

## 7. 测评与实验注意事项

这是非常关键的一节。很多历史误判都来自口径不清。

### 7.1 必须区分的结果口径

benchmark 结果至少分成三类：

1. **当前仓库真实结果**
   - 当前源码实际能跑出的结果
2. **历史 generator-only 结果**
   - 主要用于说明 `themed_v1` 的成效和时间表现
3. **历史 heavy optimizer 结果 / 潜力**
   - 主要用于说明设计方向、潜力与失败原因

不能把这三类结果混在同一表里当成同一层含义。

### 7.2 单 benchmark 与全量评测集不能混淆

- 单 benchmark 跑出更高 ceiling
  - 只能说明该策略**有潜力**
- 全量评测集稳定结果
  - 才能说明它是更成熟的系统性收益

尤其要防止：

> 把“偶然单跑高点”当成稳定结论。

### 7.3 当前 heavy optimizer 的时间不能当成熟效率结果

这一点要明确。

对于性能/时间汇报：

- 不要优先拿当前 heavy optimizer 的运行时间做主结论
- 因为它本身：
  - 不成熟
  - 不稳定
  - 也不是按效率优先设计的

### 7.4 时间汇报的优先口径

如果要凸显 generator 改进的成效，时间对比应优先使用：

- **当时 head baseline**
- 对比
- **仅实现 themed_v1 的快速版本**

也就是 generator-only 版本。

参考：

- `/home/wuyunxiang/project_memory/cover-allocate-select/generator_only_timing_compare_compact.json`

### 7.5 `coverme` 对比要注明口径

如果后续要对比 `coverme`：

- 要明确说明 `coverme` 原仓库未改
- 评测是在副本里做的适配
- 单 benchmark 有超时设置

如果后续需要继续查 `coverme` 历史结果，可以到 `project_memory/cover-allocate-select/` 下的紧凑结果文件中查找，但仓库内文档不再固定绑定旧命名口径。

### 7.6 `target_input.txt` 变更后要重新配置

这个是非常具体、但很容易踩坑的点：

> 修改 `target_input.txt` 以后，必须重新跑 `cmake -S ... -B build` 再 build，  
> 才会让插桩目标真正切换。

否则很容易出现：

- summary 看起来像另一个 benchmark 的 node count
- 误以为修复生效或失效

### 7.7 `process-count=1` 与 `process-count>1` 的意义不同

这在 shared / 并发问题定位时尤其重要：

- `process-count=1`
  - 更接近“分支是否可达”
- `process-count>1`
  - 更容易暴露 shared、同步、调度、竞争带来的问题

因此两种结果不能混着解释。

### 7.8 覆盖表格口径

后续表格统一使用：

- **覆盖数 / 理论可覆盖数 / 总数**

这里：

- 覆盖数
  - 当前策略真实达到的覆盖量
- 理论可覆盖数
  - 当前阶段基于可达性分层得到的上界估计
- 总数
  - 插桩得到的总目标数

### 7.9 理论可覆盖数不是绝对真值

它是：

- 当前阶段的 reachability / path-conflict / host-rounding 分层结论

不是形式化证明。  
后续如果理解更深入，可以更新。

### 7.10 当前统一评测脚本

当前仓库已经补入一个长期复用的评测脚本：

- `/home/wuyunxiang/cover-allocate-select/scripts/evaluate_runnable68_3s.py`

它的职责是：

1. 从 68 benchmark catalog 读取评测列表
2. 自动改写 `target_input.txt`
3. 对每个 benchmark 重新：
   - `cmake -S . -B build`
   - `cmake --build build -j`
4. 先用统一口径运行一次 3s ceiling measurement：
   - `--base-seed 42`
   - `--target-coverage-ratio 1.0`
   - `--time-limit-seconds 3`
5. 再把该 benchmark 在 3s 内测得的覆盖上限换成 `--target-coverage-ratio`，做第二次 replay run
6. 解析：
   - `output/coverage_run_summary.txt`
   - `output/instrumentation_result.txt`
7. 生成：
   - `output/<result-dir>/runnable68_3s_evaluation.md`
   - `output/<result-dir>/runnable68_3s_evaluation.json`
   - `output/<result-dir>/runnable68_3s_evaluation.state.json`

调度语义要特别说明清楚：

- 评测脚本是**按 benchmark 顺序串行执行**的
- 脚本本身**不会并行跑多个 benchmark**
- 单个 benchmark 是否并发，只取决于该次程序运行传入的：
  - `--process-count`
- 也就是说：
  - 脚本层面是顺序测评
  - benchmark 内部仍然可以按程序自己的多进程机制并发执行

它不是一次性的实验脚本，而是后续所有 generator / optimizer 改进版本都应优先复用的统一评测入口。

建议：

- 同一个代码版本中断后继续跑，复用同一个 `--result-dir`
- 不同优化版本做对比时，使用不同的 `--result-dir`
- 如果要在同一目录下从头重跑，显式加 `--fresh`
- `--fresh` 会立即重置脚本管理的三份结果文件，然后从头重跑
  - 即使 `--result-dir` 与旧实验相同、其它参数也变了，也不会继续沿用旧 state
  - 但它不会删除结果目录下脚本不管理的其它额外文件

最常用的命令形态：

```bash
python3 scripts/evaluate_runnable68_3s.py --result-dir baseline
python3 scripts/evaluate_runnable68_3s.py --result-dir baseline --fresh
python3 scripts/evaluate_runnable68_3s.py \
  --result-dir smoke \
  --benchmarks traffic_light_ctrl,igam,pow
```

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

### 7.11 当前 68 benchmark 评测口径

当前环境统一评估口径已经固定为：

- **68 个可运行 benchmark**

当前统一评测产物固定写到：

- `output/<result-dir>/runnable68_3s_evaluation.md`
- `output/<result-dir>/runnable68_3s_evaluation.json`
- `output/<result-dir>/runnable68_3s_evaluation.state.json`

其中：

- `.md`
  - 人读版评测报告
- `.json`
  - 机器读版结果
- `.state.json`
  - 断点续跑状态
  - 每完成一个 benchmark 就会原子更新一次
  - 所以后续即使中途崩溃，也可以直接续跑

### 7.12 当前时间字段口径

当前时间字段必须按两层理解：

#### business

- `actual_business_execution_seconds`
  - 由 `main` 负责
  - 表示：
    - `actual_business_start_ns` 到 `actual_business_end_ns`
  - 在评测脚本里，它来自第二次 replay run
  - 表示达到 3s 测得覆盖上限所需的主程序级业务执行时间

#### core

- `core_execution_elapsed_ns`
  - 来自各进程覆盖事件输出
  - 表示：
    - 该进程从自身 core 执行起点到这次新覆盖事件的时间

- `max_core_execution_seconds`
  - 由 `main` 汇总
  - 取所有进程输出里最大一个 `core_execution_elapsed_ns`
  - 在评测脚本里，它同样来自第二次 replay run
  - 它表示：
    - **最晚一次产生新覆盖事件的进程时间**
  - 它不是：
    - 最长进程的真实 wall-clock 总时长

以后汇报和对比时，不要把这两层语义混在一起。

### 7.13 评测脚本的断点续跑语义

当前评测脚本默认支持断点续跑：

- 如果 `output/<result-dir>/runnable68_3s_evaluation.state.json` 已存在
- 且当前命令行参数签名一致
  - `time_limit_seconds`
  - `base_seed`
  - `process_count`
  - `requested_subset`
- 那么脚本会自动跳过已经成功完成的 benchmark

如果参数签名不一致，脚本会拒绝继续，避免把不同口径的结果混进同一个 state。

如果确实要强制从头开始：

- 使用 `--fresh`

### 7.14 回归 benchmark 的意义

回归 benchmark 不是只为了追数字，而是为了监控：

- 哪类策略在变好
- 哪类策略在变坏
- regression 是 generator 问题还是 optimizer 问题

历史上这几类 benchmark 很重要：

- `nmea_sentence_validator`
- `pow`
- `fdlibm53_s_nextafter`
- `fmod`

更适合日常快速回归的小集可以直接固定成下面两组。

#### A. generator 回归小集

优先用于：

- 恢复或重构 `themed_v1`
- 观察 generator-only 改动是否真的提高“接近有效路径区”的能力

建议小集：

- `nmea_sentence_validator`
  - 多个字符/边界条件叠加，能较好体现 structured tuple sampling 的价值
- `protocol_parser`
  - 适合观察 structured sampling 是否更容易进入正确的 guard/path 区域
- `traffic_light_ctrl`
  - 结构清晰，成本低，适合做 generator 的快速 smoke
- `advanced_battery_mgmt`
  - 多参数、工程风格明显，适合观察 generator 在更大输入维度下是否仍有稳定收益

#### B. optimizer 回归小集

优先用于：

- 恢复 diagnostics / blocker snapshot
- 重做 local optimizer / post-polish
- 检查局部搜索是否有提升，同时避免明显 regression

建议小集：

- `nmea_sentence_validator`
  - 典型 local-boundary / exact-value 观测点，最适合看 optimizer 的真实细粒度能力
- `pow`
  - 历史上既体现潜力，也容易体现回归，是非常好的 optimizer sentinel
- `fdlibm53_s_nextafter`
  - 适合提醒接手者区分“真实 optimizer 欠账”和“host-rounding / internal-state locked”
- `fmod`
  - 历史上出现过回归，适合用来监控策略修改是否伤害已有能力

具体解释可参考：

- `/home/wuyunxiang/project_memory/cover-allocate-select/c3_regression_and_potential_notes_20260521.md`

### 7.15 汇报时的推荐表达

如果 optimizer 仍未成熟，应明确写成：

- 设计思路
- 潜力
- 失败原因
- 回归分析

而不是把它包装成：

- 稳定成熟版本

---

## 8. 参考源码与归档地图

### 8.1 当前仓库中必须先读的源码

#### `input_generator`

- `/home/wuyunxiang/cover-allocate-select/include/process/components/input_generator.h`
  - 当前 generator 的公开接口与基本成员结构。
- `/home/wuyunxiang/cover-allocate-select/src/process/components/input_generator.cpp`
  - 当前 baseline float sampler 的真实行为。

#### `optimizer`

- `/home/wuyunxiang/cover-allocate-select/include/process/components/optimizer/optimizer.h`
  - 当前 optimizer 的接口、输入输出、成员状态。
- `/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/optimizer.cpp`
  - 当前 baseline optimizer 的真实执行路径。
- `/home/wuyunxiang/cover-allocate-select/include/process/components/optimizer/kernel/options.h`
  - 当前 kernel 默认参数。
- `/home/wuyunxiang/cover-allocate-select/src/process/components/optimizer/kernel/powell.cpp`
  - 当前 Powell 细节入口。

#### 评测脚本

- `/home/wuyunxiang/cover-allocate-select/scripts/evaluate_runnable68_3s.py`
  - 当前统一 68 benchmark 评测的长期复用入口。
- `/home/wuyunxiang/cover-allocate-select/scripts/runnable68_benchmark_catalog.json`
  - 当前统一 68 benchmark 评测集合的静态来源。

### 8.2 外部归档中必须先读的设计备忘

- `/home/wuyunxiang/project_memory/cover-allocate-select/input_generator_strategy_memory_20260520.md`
  - 历史 `themed_v1` 的核心设计与最值得保留的 generator 经验。
- `/home/wuyunxiang/project_memory/cover-allocate-select/optimizer_strategy_memory_20260520.md`
  - 历史 optimizer 的核心策略、问题分析和不应遗忘的判断。
- `/home/wuyunxiang/project_memory/cover-allocate-select/c3_regression_and_potential_notes_20260521.md`
  - 回归 benchmark、历史高点与汇报口径。
- `/home/wuyunxiang/project_memory/cover-allocate-select/HEAD_REBUILD_REFERENCE_20260521.md`
  - 从 `HEAD` 重建时的整体提醒和顺序参考。

### 8.3 历史实现快照中必须对照的材料

- `/home/wuyunxiang/project_memory/cover-allocate-select/source_snapshot_pre_head_reset_20260521/`
  - 历史实现的完整源码快照。
- `/home/wuyunxiang/project_memory/cover-allocate-select/source_snapshot_pre_head_reset_20260521_files.txt`
  - 快速看历史改动涉及哪些文件。
- `/home/wuyunxiang/project_memory/cover-allocate-select/source_snapshot_pre_head_reset_20260521.patch`
  - 如果要做 diff 级对照，这份最方便。

### 8.4 历史结果与口径资料

- `/home/wuyunxiang/project_memory/cover-allocate-select/generator_only_timing_compare_compact.json`
  - generator-only 的效果与时间口径。
- `/home/wuyunxiang/project_memory/cover-allocate-select/project_c3_phase2_results_compact.json`
  - 局部阶段性结果。
- `/home/wuyunxiang/project_memory/cover-allocate-select/theoretical_coverability_overrides.json`
  - 理论可覆盖数的覆写口径。

---

## 9. 建议的重新落实顺序

下面这套顺序是为了：

- 降低迷失风险
- 控制回归
- 避免一上来就把 generator / optimizer / shared / report 全缠在一起

它是**推荐路径**，不是禁止在充分理解后提出更优总体方案。

### 第一步：先建立整体理解

先把本项目看成：

- 插桩
- shared
- generator
- selection / task scheduling
- optimizer

这五层协作系统，而不是只盯一个文件。

### 第二步：先恢复并验证 `input_generator`

因为：

- generator 的改进更稳、更容易单独体现
- generator-only 结果本来就足以证明它有明显价值

建议顺序：

1. 读当前源码
2. 读 `input_generator_strategy_memory_20260520.md`
3. 对照历史快照恢复 `themed_v1` 主体思想
4. 用 generator-only 历史结果做第一阶段对照

### 第三步：再恢复 optimizer 的基础诊断能力

在重做 optimizer 主体之前，应先恢复：

- diagnostics
- blocker snapshot
- 更清楚的 progress 观测

因为如果没有这些，后面 optimizer 只会进入盲调。

### 第四步：再实现或重构 optimizer 主体

这一步不建议机械照抄历史 heavy 版本。  
更建议：

- 先吸收已有经验
- 再决定是否继续沿历史主线，还是重构成更统一的新框架

### 第五步：每一步只在小 benchmark 集上回归

不要一上来就全量评测。  
先用小样本看：

- 改动到底帮助了什么类型的问题
- 又伤了什么类型的问题

### 第六步：稳定后再扩大到全量评测集

只有在小集上稳定后，再扩大到全量。

### 第七步：如果 optimizer 仍未成熟，汇报中要诚实定位

应写成：

- 设计与潜力轨道
- 而非成熟稳定成品

这是历史上已经确认的重要汇报边界。

---

## 10. 开放问题与鼓励继续探索的方向

下面这些点，不应被旧方案封死。

### 10.1 generator 方向仍然开放

值得继续想：

- `themed_v1` 是否已经是最自然的结构化采样？
- 是否可以用更统一的机制整合：
  - theme
  - bias
  - exact / nudged exact
  - overlay

### 10.2 optimizer 方向仍然开放

值得继续想：

- 历史 ULP 精修是不是最终最好主线？
- 是否存在更自然的局部搜索框架？
- progress comparison 是否应该彻底摆脱压缩 score？
- kernel 是否应继续沿 Powell/basinhopping，还是应考虑更适合 comparator-friendly 的结构？

### 10.3 reachability 分层仍然开放

当前“理论可覆盖数”不是最终真理。  
如果后续模型能更深入地区分：

- reachable
- nonlocal
- path-conflicting
- likely unreachable

是很有价值的。

### 10.4 交接文档本身不是路线锁定

再次强调：

> 本文记录的是“高价值经验与证据”，  
> 不是“唯一正确路线”。

如果后续接手者在充分理解这些证据后，能提出：

- 更强的 structured generator
- 更低失真的 progress/objective 表达
- 更统一、更成熟的 local optimizer

那正是这份交接文档希望促成的结果。

---

## 11. 最短行动建议

如果你是新接手者，推荐第一天只做这 5 件事：

1. 读本交接文档  
2. 读当前 `input_generator` 与 `optimizer` 源码入口  
3. 读两份历史设计备忘：
   - `input_generator_strategy_memory_20260520.md`
   - `optimizer_strategy_memory_20260520.md`
4. 读 `HEAD_REBUILD_REFERENCE_20260521.md`
5. 看一遍历史结果口径文件，确认“当前真实 / 历史有效 / 潜力观察”的边界

这样之后再开始改代码，通常不会迷路。
