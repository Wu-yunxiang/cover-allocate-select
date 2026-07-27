# 静态插桩模块实现总结

## 运行时设计方案（Step 3，待实施）

### 核心需求

1. **避免平方复杂度**：长链路径上分支 B3 的变量计算依托 B2，B2 依托 B1，不应每次从头算
2. **不重复计算**：多个目标的公共前缀分支只算一次
3. **统一函数**：前置计算 + 实际执行合并，无重复
4. **高效**：性能瓶颈，要求 O(N + K·L) 而非 O(N²)
5. **分支列表由外部传入**：运行时动态选择计算哪些分支

### 当前 `__front_eval` 如何避免平方复杂度

`__front_eval` 是直线函数，按拓扑序克隆了所有指令。中间值（如 `a = x*2; b = a+1; c = b*3`）每个只计算一次，后续分支直接复用。O(L) 而非 O(L²)。

### 方案：`__front_eval` + `__fe_results[]` + 外部组装

**编译时**：
- `__front_eval(double* params)`：直线函数，计算所有可前置分支，将每个分支的 `taken_true`、`lhs`、`rhs` 存入全局数组 `__fe_results[]`
- `__fe_branch_table[]`：每个条目 `{br_id, cmp_id, is_int}` — 编译时已知

**运行时**：
1. 调用 `__front_eval(params)` — O(N)，一次计算所有可前置分支
2. 外部根据树结构和目标列表，查 `ancestor_nodes` 确定每个目标路径上的分支
3. 对每个目标，遍历其路径上的分支，查 `__fe_results[]` 获取 `taken_true`，计算 satisfied_count + unsatisfied_distance_sq

**与实际执行的合并**：
- 如果目标路径上有非可前置分支 → 需要实际执行 `__function_under_cover_entry(params)`
- `__pen` 对可前置分支看到已覆盖 → 幂等跳过
- `__pen` 对非可前置分支正常记录

### 距离公式提取

从 `pen_runtime.cpp` 提取 `compute_distance` 到 `branch_distance.h/cpp`：

```
branch_distance.h:
  double compute_branch_distance(double lhs, double rhs, uint32_t cmp_id, bool is_int, bool taken_true);
```

`pen_runtime.cpp` 改为 include `branch_distance.h`。运行时组装函数也 include。

### 调用流程

**评估阶段**（多个未覆盖目标）：
```
1. __front_eval(params)                           // O(N)
2. 对每个目标:                                     // O(K·L)
   - 从 ancestor_nodes 确定路径上的分支
   - 查 __fe_results[br_id] 获取 taken_true, lhs, rhs
   - satisfied_count++ 或 unsatisfied_distance_sq += distance²
3. 如果所有分支都在 __fe_results 中 → 返回结果
4. 否则 → __function_under_cover_entry(params)    // 实际执行
```

**求解阶段**（单个目标）：同上，K=1。

### 待实施步骤

| 步骤 | 内容 | 依赖 |
|------|------|------|
| 3a | 距离公式提取到 branch_distance.h/cpp | pen_runtime.cpp |
| 3b | `__fe_results[]` 全局数组 + `__front_eval` 改为存储结果 | front_eval_emit.cpp |
| 3c | 运行时组装函数 | branch_distance.h + 树结构 |
| 3d | optimizer/GE 集成 | 3a-c |

---

## 已实现模块（70d477c → HEAD）

### Step 0：编译管线改造

- clang flags: `-g -fno-math-errno -fno-trapping-math`
- opt pipeline: `function(mem2reg),insert-cover`
- 文件: `CMakeLists.txt`

### Step 1：树结构构建（含路径补全）

- `all_paths_reach()` 替代 `can_reach()`：检查所有路径是否到达（后支配语义）
- `find_shortest_condition_path()` BFS：找最短条件路径（条件数最少）
- 路径补全：if-elseif-else 中部分路径有 early return 时，将后支配者串联到树路径
- `chain_map` 动态覆盖：DFS 中遇到需要补全的 block，串联路径上所有中间分支
- 支持 BranchInst / SwitchInst / IndirectBrInst
- 树路径完整性：root→node 路径包含所有后支配者（到 node 的每条路径必经的分支）
- 文件: `insert_cover_pass.cpp`

### Step 2a：纯度分析

- 两层递归纯度判定（Layer-1 + Layer-2 PHI 穿透）
- PHI 最大不动点解锁（工作表 + GFP 协归纳）
- alloca: 非逃逸 + 全 store 纯 + 路径必经 store（前向 DFS 缓存）
- 复合类型 alloca 保守拒绝（sound）
- 3+ way PHI 保守拒绝（sound，P(f) 与实际一致）
- readnone: LLVM18 memory(none) + 自建递归体扫描
- GEP 索引纯度检查 + 参数依赖追踪
- 文件: `front_eval_purity.cpp` (~750 行)

### Step 2b：wrapper 克隆

- use-def DAG 收集 + if-conversion + `__front_eval` wrapper
- 支配链 CmpInst 扩展（纯度缓存 O(R·B + unique·D)）
- worklist 拓扑克隆（跨块依赖按就绪度迭代）
- PHI→select: find_phi_selector 优先 + path_cond 回退
- alloca 虚拟值: load+select+store 按路径条件合并
- GEP 索引类型: 使用原始 GEP 的 getSourceElementType()
- `__front_eval` 在 `__function_under_cover_entry` 入口自动调用
- 文件: `front_eval_emit.cpp` (~630 行)

### Step 2c：依赖位掩码

- reachability_deps: 反向 CFG 可达性（所有可能路径上的分支依赖并集）
- control_only_deps = reachability_deps - own_numerical_deps
- 对所有分支计算（不仅可前置分支）
- 文件: `insert_cover_pass.cpp`

### Step 2d：一致性验证

- FE_VERIFY 环境变量触发 verify 全局数组
- `front_eval_verify` 程序: 100 随机输入比较 front-eval vs actual
- 编码: 0=未到达, 1=false, 2=true
- 文件: `front_eval_verify.cpp` (~100 行)

### 共享 helper 提取

- `strip_pointer`, `is_pure_instruction_type`, `unwrap_di_type`, `load_unsigned_parameter_flags`
- 提取为 inline 到 `front_eval_emit.h`
- 消除跨文件重复

---

## 产物

### 产物 1: `output/instrumentation_result.txt`

树结构元数据，运行时 `initialize_instrumentation_state()` 读取。

格式:
```
<param_count> <node_count>
<parent> <child>
...
```

### 产物 2: `output/front_eval_p_ratio.txt`

前置率统计。

格式:
```
P(f) = 57/57 = 100%
Layer-1: 42/57
Layer-2 gain: 15 branches
```

### 产物 3: `output/front_eval_status.txt`

每分支前置状态。

格式:
```
branch_id  layer  own_deps(hex)
0  1  0x2
1  2  0x1
```

layer: 0=不可前置, 1=Layer-1, 2=Layer-2

### 产物 4: `output/front_eval_deps.txt`

每分支输入变量依赖位掩码（对所有分支）。

格式:
```
branch_id  own_deps  reach_deps  control_deps
0  0x2  0x3  0x1
```

- own_deps: 参数直接流入条件数值计算的位掩码
- reach_deps: 影响可达性的所有参数并集
- control_deps: 仅控制流影响的参数 (= reach_deps - own_deps)

### 产物 5: `__front_eval` 函数（嵌入 IR）

直线函数，计算所有可前置分支并调用 `__pen`。`__function_under_cover_entry` 入口自动调用。

### 产物 6: `__fe_verify_taken/actual`（仅 FE_VERIFY=1）

`[N x i8]` 全局数组，`front_eval_verify` 程序使用。

---

## 已知限制

| 限制 | 类型 | 影响 | 说明 |
|------|------|------|------|
| 复合类型 alloca | 过于保守 | 数组/结构体 load 一律拒绝为 pure | sound；标量 alloca 不受影响 |
| 递归纯函数 | 过于保守 | 递归 helper 被误判为 impure | sound；benchmark 无递归 |
| 3+ way PHI | 过于保守 | 不克隆，留给实际执行 | sound；P(f) 报告一致 |
| 常量提取 | 未实施 | C2 的桶权重配置缺少编译时信息 | 待 Step 2e 实施 |

---

## 验证结果

| Benchmark | P(f) | Layer-1 | Layer-2 | 100 输入 mismatch | 树节点数 |
|-----------|------|---------|---------|-------------------|---------|
| nmea | 19/19=100% | 18 | 1 | 0/100 | 38 |
| e_asin | 7/7=100% | 7 | 0 | 0/200 | 14 |
| e_pow | 57/57=100% | 42 | 15 | 0/1321 | 114 |
| e_fmod | 4/30=13.3% | 4 | 0 | 0/248 | 60 |

fmod 低 P(f) 正确: 26 分支依赖循环修改的 alloca。

---

## 时间复杂度

```
O(R·B + unique_cmps·D + C·(B+E) + P²·D + F·I_F + A·S·D)
```

- R: DAG 相关指令数
- B: 基本块数
- D: use-def 递归深度 (≤256)
- C: 条件分支数
- E: CFG 边数
- P: PHI 节点数
- F: 被调用函数数
- A: alloca 数
- S: 每个 alloca 的 store 数

最大瓶颈（支配链扩展 R·B·D）已通过纯度缓存优化为 R·B + unique·D。

e_pow 实测 10-40ms（含 LLVM 框架开销）。

---

## 正确性证明

### 纯度分析 sound

`check_value_purity(V)` 返回 Pure ⟹ V 的值可由函数参数和常量静态确定。

结构归纳: Argument/Constant → Pure; 纯算术 → operand 递归; alloca load → 非逃逸+全store纯+路径必经store; 常量全局 load → GEP 索引纯; readnone call → 实参递归; resolved 2-way PHI → incoming 递归.

### PHI→select sound

对非循环 2-way PHI: DAG 中每个 block 有唯一支配路径 → path_cond 精确 → select 正确。循环 PHI 有自引用 → resolve_phis 排除。3+ way PHI → 保守拒绝。

### 路径必经 store sound

前向 DFS 精确计算"无 store 可达块集"。load 在 unsafe block → 存在 store-free 路径 → 可能读到 undef → 拒绝。

### reachability_deps sound

反向 CFG 可达性枚举所有可能路径上的分支。参数 p 影响可达性 ⟺ p 在某条路径上某个分支的 own_deps 中。

---

## 文件清单

| 文件 | 状态 | 说明 |
|------|------|------|
| `CMakeLists.txt` | 修改 | 管线 + FE_VERIFY + verify 目标 |
| `include/instrumentation/insert_module/front_eval.h` | 新增 | 纯度分析 API + AnalyzeContext |
| `include/instrumentation/insert_module/front_eval_emit.h` | 新增 | emit API + 共享 inline helper |
| `src/instrumentation/insert_module/front_eval_purity.cpp` | 新增 | 纯度分析实现 (~750 行) |
| `src/instrumentation/insert_module/front_eval_emit.cpp` | 新增 | wrapper 克隆实现 (~630 行) |
| `src/instrumentation/insert_module/front_eval_verify.cpp` | 新增 | 一致性验证 harness (~100 行) |
| `src/instrumentation/insert_module/insert_cover_pass.cpp` | 修改 | 分析调用 + emit + 输出 + verify |
