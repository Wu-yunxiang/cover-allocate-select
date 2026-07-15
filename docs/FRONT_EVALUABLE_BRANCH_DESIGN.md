# 分支条件前置可评估改造方案

## 1. 动机

当前 scorer 的 `depth_gap` 仅统计实际执行路径上未满足的祖先分支（即 `__pen` 追踪到的深度）。大量"后续条件仅依赖函数参数、根本不需要实际执行就能算出"的分支被忽略，导致真正接近目标的高质量候选输入得分偏低，降低了筛选效率。

**改造目标**：在入口处静态评估所有"入口可计算"的分支条件，在 scorer 中将前置评估的满足深度纳入 `depth_gap`，实现"能算多深就计多深"。

---

## 2. 编译管线改造

### 2.1 当前管线

```
clang -O0 -emit-llvm foo.c -o foo.bc
opt -passes=insert-cover foo.bc -o instrumented.bc
clang -c instrumented.bc -o target.o
```

### 2.2 改造后管线

```
clang -fno-math-errno -fno-trapping-math -O0 -emit-llvm foo.c -o foo.bc
opt -passes=mem2reg,function-attrs,insert-cover foo.bc -o instrumented.bc
clang -c instrumented.bc -o target.o
```

### 2.3 新增 flag 与 pass 说明

| 改动 | 位置 | 作用 | 是否影响执行结果 |
|------|------|------|:---:|
| `-fno-math-errno -fno-trapping-math` | clang 编译 flag | libm 调用（sin/exp/log/fabs/sqrt 等）→ LLVM intrinsic，自带 readnone | 否 |
| `mem2reg` | opt 管线前缀 | 将 alloca/store/load 提升为 SSA phi 节点，暴露纯运算链 | 否 |
| `function-attrs` | opt 管线前缀 | 自动扫描函数体，标注 readnone 等属性 | 否 |

**三条均不改变任何 benchmark 的执行结果和覆盖率**：

- `-fno-math-errno` 仅删去 errno 写操作（benchmark 全部不读 errno，等效 No-Op）
- `mem2reg` 只重组 IR 结构，不改变计算顺序或分支语义
- `function-attrs` 只加元数据标注，不动任何指令

---

## 3. 静态分析：两层可前置判定规则

### 3.1 核心定义：入口可计算

一个 LLVM Value 是"入口可计算"的，当且仅当：其值可通过函数参数和常量**在入口处仅靠求值**得到——不依赖执行路径、不依赖程序状态。

### 3.2 第一层——值纯净度递归判定

**递归传播基（叶子——总是可计算）**：

```
Argument（函数参数）          → 可计算
ConstantInt / ConstantFP      → 可计算
```

**传播规则（若全部 operand 可计算，则结果可计算）**：

```
纯算术: fadd, fsub, fmul, fdiv, frem, add, sub, mul,
         sdiv, udiv, srem, urem, fneg
位运算: shl, lshr, ashr, and, or, xor
类型转换: trunc, zext, sext, fpext, fptrunc,
           fptosi, fptoui, sitofp, uitofp
其他: select, getelementptr, extractvalue, extractelement,
       insertvalue, insertelement, freeze
```

**CallInst 的特殊处理**：

```
CallInst → callee 有 readnone 属性 AND 所有实参可计算 → 可计算
CallInst → 无 readnone 属性 → 不可计算
```

关于 `readnone` 的判定：
- LLVM 内建 intrinsic（如 `@llvm.fabs.f64`、`@llvm.sqrt.f64`、`@llvm.sin.f64`）自带 readnone
- 自定义函数由管线中的 `function-attrs` pass 自动推断标注
- 外部非 readnone 调用（如无 `-fno-math-errno` 时编译的数学库调用）保守视为不可计算

**无条件拒绝（一旦遇到即停止传播）**：

```
PHINode                   → 不纯净（第一层拒绝；第二层可能挽救）
CallInst（无 readnone）   → 不纯净
LoadInst                  → 不纯净
StoreInst / AtomicRMWInst 等 → 非值指令，不参与判定
```

**注意**：mem2reg 已消去所有 local 变量的 alloca/store/load（转为 phi + 纯运算），故 Load 规则仅对极少数逃逸地址（传地址给外部函数等）触发。

### 3.3 第二层——PHI 穿透

第一层遇到 PHI → 无条件判不可计算。但因 mem2reg 将纯计算路径汇合大量转化为 PHI，若全盘拒绝将损失性能。第二层专门处理这种"if-else 包裹的纯计算汇合"。

**PHI 被穿透的条件（全部满足时才解锁）**：

```
(i)   该 PHI 的所有 incoming value 各自均"入口可计算"
       （按第一层或已经由第二层解锁后的规则判定）
(ii)  区分进入各前驱基本块的选择器分支（control-flow 条件）
       也在第一/二层可解集中
(iii) 无 incoming value 引用该 PHI 自身（无自指；若有则是循环 PHI）
```

**实现方式：拓扑依赖迭代解锁**

不是一次性递归，而是按拓扑依赖逐轮解锁：

```
第一轮：叶子 PHI（所有 incoming 为参数/常量/纯运算/已标注 readnone 的 call）
          → 标记为"第二层可解"，成为下游使用的合法可计算值
第二轮：依赖第一轮已解锁 PHI 的 PHI → 解锁
...
重复至不动点（无新 PHI 可解锁）
```

**为什么自指 PHI 无法穿透——循环中的计数器变量**：

```
loop:
  %i = phi [0, entry], [%i_next, body]   ; ← incoming 引用自身
  %i_next = add %i, 1
```

`%i_next` 的 operands 中有 `%i`（该 PHI 自身），依赖图有环。
不执行循环就无法确定跑了几轮 → 入口不可计算 → 不穿透。

**为什么 selector 不在可解集中就无法穿透——全局变量分歧**：

```c
extern int global_counter;

if (global_counter > 0)           // 不是参数，不是常量，永远不可计算
    z = x + 10.0;
else
    z = x + 20.0;

// 此处 z = phi [z_then, ...], [z_else, ...]
// PHI 的 selector 不纯 → 无法确定走哪条路 → 不穿透
```

**始终排除的 PHI 类型总结**：

| 情况 | 原因 | 是否可解 |
|------|------|:---:|
| incoming 全纯 + selector 纯 | 正常 if-else 汇合 | ✓ |
| incoming 含不可计算的 CallInst | 外部黑箱 | ✗ |
| incoming 引用自身 | 循环迭代 | ✗ |
| selector 分支不可计算 | 无法判定走哪条路 | ✗ |
| incoming 含逃逸 Load | 内存状态依赖 | ✗ |

### 3.4 两层覆盖预估

| Benchmark | 总分支（约） | 第一层 | 第二层额外 | 两层合计 |
|-----------|:---:|:---:|:---:|:---:|
| nmea_sentence_validator | 16 | 15 (94%) | 1 | 16 (100%) |
| fdlibm53_e_pow | 57 | ~43 (75%) | ~14 | ~57 (100%) |
| 全部 67 benchmark（预估值） | | ~80% | +~15pp | ~95%+ |

nmea 第二层仅解锁 `valid_chars >= 2` 一个 PHI 分支。fdlibm 第二层解锁约 14 个分支——包括 `yisint` 的路径汇合和 `t1/t2` 的 if-else 汇合。

### 3.5 为什么无需第三层

第二层已覆盖所有可解 PHI。不可解的 PHI 全部落入以下三种之一：自指（循环），selector 不可计算（全局/外部状态），incoming 不可计算（Call 无 readnone / Load 逃逸）。继续放松规则需要值范围分析、路径可达性分析或符号执行——复杂度跳升，收益递减（第二层已回收了基准中的 ~15pp）。

---

## 4. 运行时集成

### 4.1 整体数据流

```
编译时（LLVM pass，一次性运行）：

    目标源码
      ↓
    mem2reg → function-attrs → insert-cover
      ↓                          ↓
    instrumented.bc           front_eval.bin
    （常规产物）               （新增产物）

运行时（每次候选输入评估，pen_runtime 执行）：

    候选输入参数 (double[param_count])
      ↓
    evaluate_front_branches()     ← 读取 front_eval.bin，执行字节码
      ↓ 写入前置覆盖到位图
    目标函数执行                  ← __pen 追记实际执行覆盖
      ↓ 两者位图合并
    compute_score()               ← depth_gap 取前置与执行中的更优者
      ↓
    score = depth_gap + raw_distance/(1 + raw_distance)
```

### 4.2 front_eval.bin 文件结构

```
┌─────────────────────────────────────────────────────┐
│ struct front_eval_header {                          │
│     uint32_t param_count;         // 参数个数       │
│     uint32_t const_count;         // 常量池条目数   │
│     uint32_t branch_count;        // 前置分支总数   │
│     uint32_t max_branch_id;       // 全局最大 br_id │
│ };                                                  │
├─────────────────────────────────────────────────────┤
│ struct double_const {                               │
│     uint64_t bits;   // IEEE 754 位模式             │
│ } const_table[const_count];                         │
├─────────────────────────────────────────────────────┤
│ struct front_eval_branch {                          │
│     uint32_t br_id;             // 分支 ID          │
│     uint32_t node_true;         // 走 true 的输出节点│
│     uint32_t node_false;        // 走 false 的输出节点│
│     uint32_t eval_order;        // 1 = 第一层       │
│                                 // 2+ = 第二层按依赖序│
│     uint32_t bytecode_offset;   // 字节码池内偏移   │
│     uint32_t bytecode_len;      // 字节码指令条数   │
│ } branch_table[branch_count];                       │
├─────────────────────────────────────────────────────┤
│ uint8_t bytecode_pool[...];     // 字节码指令池     │
└─────────────────────────────────────────────────────┘
```

**各项设计依据**：

- `node_true` / `node_false` 直接嵌入分支条目——避免运行时查 br_id→node 表，O(1) 直接写位图
- `eval_order` 确保第二层分支按拓扑序求值（依赖的前置分支先算完）
- 常量池存 `uint64_t bits` 而非 `double`——部分常量在源码中为 hex 位模式（如 `0x7fffffff`、`0x3ff00000`），存为 double 字面量会丢失位精确性；存 bits 后在运行时通过 `memcpy` 转回 double 保持位精确

### 4.3 字节码指令集

#### 参数与常量加载

| 指令 | 编码 | 行为 |
|------|------|------|
| `OP_LOAD_PARAM idx` | 0x01 | `push params[idx]` |
| `OP_LOAD_CONST idx` | 0x02 | `push const_table[idx]`（double） |
| `OP_LOAD_CONST_INT idx` | 0x03 | `push (double)(int32_t)const_int_table[idx]` |

#### 浮点运算

| 指令 | 编码 | 行为 |
|------|------|------|
| `OP_FADD` | 0x10 | `b=pop; a=pop; push a+b` |
| `OP_FSUB` | 0x11 | `b=pop; a=pop; push a-b` |
| `OP_FMUL` | 0x12 | `b=pop; a=pop; push a*b` |
| `OP_FDIV` | 0x13 | `b=pop; a=pop; push a/b` |
| `OP_FABS` | 0x14 | `push fabs(pop)` |
| `OP_FNEG` | 0x15 | `push -(pop)` |

#### 整数运算

| 指令 | 编码 | 行为 |
|------|------|------|
| `OP_IADD` | 0x20 | `b=(int32); a=(int32); push (double)(a+b)` |
| `OP_ISUB` | 0x21 | `b=(int32); a=(int32); push (double)(a-b)` |
| `OP_IMUL` | 0x22 | `b=(int32); a=(int32); push (double)(a*b)` |
| `OP_IAND` | 0x23 | `b=(int32); a=(int32); push (double)(a&b)` |
| `OP_IOR` | 0x24 | `b=(int32); a=(int32); push (double)(a\|b)` |
| `OP_IXOR` | 0x25 | `b=(int32); a=(int32); push (double)(a^b)` |
| `OP_ISHL` | 0x26 | `b=(int32); a=(int32); push (double)(a<<b)` |
| `OP_ILSHR` | 0x27 | `b=(int32); a=(int32); push (double)((uint32)a>>b)` |
| `OP_IASHR` | 0x28 | `b=(int32); a=(int32); push (double)(a>>b)` |

#### 位重解释（IEEE 754 位操作必备）

| 指令 | 编码 | 行为 |
|------|------|------|
| `OP_FPTOUI` | 0x30 | `push (double)(uint64_t)pop` ；double→uint64→存于 double 的 52 位内 |
| `OP_UITOFP` | 0x31 | `push memcpy_bits_to_double((uint64_t)pop)` |
| `OP_EXTRACT_HI` | 0x32 | `push (double)(int32_t)((uint64_t)pop >> 32)` ；等价 `__HI(x)` |
| `OP_EXTRACT_LO` | 0x33 | `push (double)(int32_t)pop` ；等价 `__LO(x)` |
| `OP_COMBINE_HILO` | 0x34 | `lo=pop; hi=pop; push (double)((uint64_t)hi<<32 \| (uint32_t)lo)` |

**为什么需要 EXTRACT_HI / EXTRACT_LO 而非普通类型转换**：
- `(int)3.14` 是值转换（结果 = 3）
- `__HI(3.14)` 是 bit 重解释（double 高 32 位的 IEEE 编码，结果为 `0x40091EB8`）
- 两者语义完全不同——fdlibm 用位操作判定的分支（如 `ix = hx & 0x7fffffff`）必须精确复制 IEEE 754 位布局

**为什么 FPTOUI/UITOFP 编码为"截断存储在 double 的 52-bit mantissa 范围内"**：
- 字节码栈类型统一为 `double`（简化 VM 设计）
- IEEE 754 double 有 52 位尾数，恰好能无损存储所有 32 位整数
- 对于需要 64 位整数的 `memcpy` 语义，`UITOFP` 在内部通过 `memcpy(&bits, &d, 8)` 完成完整 64-bit 转换，不经过中间整数 truncation

#### 比较指令（压栈 1.0 为 true，0.0 为 false）

| 指令 | 编码 | 对应 LLVM ICmp/FCmp |
|------|------|------|
| `OP_ICMP_EQ` | 0x40 | `icmp eq` |
| `OP_ICMP_NE` | 0x41 | `icmp ne` |
| `OP_ICMP_UGT` | 0x42 | `icmp ugt` |
| `OP_ICMP_UGE` | 0x43 | `icmp uge` |
| `OP_ICMP_ULT` | 0x44 | `icmp ult` |
| `OP_ICMP_ULE` | 0x45 | `icmp ule` |
| `OP_ICMP_SGT` | 0x46 | `icmp sgt` |
| `OP_ICMP_SGE` | 0x47 | `icmp sge` |
| `OP_ICMP_SLT` | 0x48 | `icmp slt` |
| `OP_ICMP_SLE` | 0x49 | `icmp sle` |
| `OP_FCMP_OEQ` | 0x50 | `fcmp oeq` |
| `OP_FCMP_ONE` | 0x51 | `fcmp one` |
| `OP_FCMP_OGT` | 0x52 | `fcmp ogt` |
| `OP_FCMP_OGE` | 0x53 | `fcmp oge` |
| `OP_FCMP_OLT` | 0x54 | `fcmp olt` |
| `OP_FCMP_OLE` | 0x55 | `fcmp ole` |

比较指令将 2 个 operands 从栈弹出，比较后取结果（1.0 或 0.0）压回栈。

### 4.4 运行时执行核心

`pen_runtime.cpp` 中新增 `evaluate_front_branches`：

```c
void evaluate_front_branches(const double* params,
                             const struct front_eval_header* header,
                             const uint8_t* bytecode_pool,
                             uint64_t* covered_bitmap) {
    const struct front_eval_branch* branches =
        (const struct front_eval_branch*)(header + 1);
    const struct double_const* const_table =
        (const struct double_const*)(branches + header->branch_count);

    double stack[64];
    int sp = 0;
    #define PUSH(v) stack[sp++] = (v)
    #define POP()   stack[--sp]

    for (int order = 1; order <= /* max_eval_order */; order++) {
        for (int i = 0; i < header->branch_count; i++) {
            if (branches[i].eval_order != order) continue;

            const uint8_t* ip = bytecode_pool + branches[i].bytecode_offset;
            sp = 0;
            // 字节码解释器逐条执行，结果留在栈顶
            execute_bytecode(ip, params, const_table, stack, &sp);

            double result = POP();
            uint32_t node = (result != 0.0)
                ? branches[i].node_true
                : branches[i].node_false;
            covered_bitmap[node >> 6] |= (1ULL << (node & 63));
        }
    }
    #undef PUSH
    #undef POP
}
```

**关键时序**：`evaluate_front_branches` 在 `execute_target` **之前**调用。实际执行时 `__pen` 只标记额外覆盖的新节点（重复标记同一 node 无副作用），位图中前置标记的节点自然被保留。

### 4.5 score 计算改造

`compute_current_target_score` 逻辑变更：

```
改造前:
    exec_depth_gap = target_depth - max_execution_satisfied_depth

改造后:
    front_depth_gap = target_depth - max_front_eval_satisfied_depth
    exec_depth_gap  = target_depth - max_execution_satisfied_depth
    depth_gap = min(front_depth_gap, exec_depth_gap)

    score = depth_gap + raw_distance / (1.0 + raw_distance)
```

原公式不变。`min` 保证 depth_gap 取前置评估与执行路径中更优者——前置评估永远让 score 持平或变小，不会反增。

### 4.6 复杂度边界

| 维度 | 估算 |
|------|------|
| LLVM pass 分析逻辑 | ~400 行 C++ |
| 字节码解释器 | ~300 行 C |
| 单 benchmark 平均分支数 | 30-100 |
| 每条分支典型指令数 | 15-80 |
| 单个候选输入的前置计算开销 | < 10μs |
| 管线编译时间增量 | 0（opt 管线本已有，仅前缀 pass 增量） |

字节码在编译时一次性生成、嵌入 `front_eval.bin`，运行时仅顺序解释执行——无 JIT 编译、无 LLVM 依赖。

---

## 5. 与 stagesat 的对照

| 维度 | stagesat | 本方案 |
|------|------|------|
| 目标函数形式 | Σd²（所有约束平权求和） | depth_gap + d/(1+d)（深度优先） |
| 多阶段搜索 | 三阶段（Square→ULP→Discrete） | 退层衰减 W→0（沿用） |
| 前置评估 | **无**（仅从 1.0 起点搜索） | **有**（入口评估所有参数纯分支） |
| 改进方向 | 已落地 | 补充入口筛选质量 |
| 求解机制 | 依赖 SMT 约束求解 + 线性投影 | 依赖分支距离引导的数值优化 |
| 输入生成 | N/A（从固定起点开始） | 12 桶马氏链 IEEE 754 全范围采样 |

---

## 6. 实施步骤

1. **修改 CMakeLists.txt**：clang 编译 obj 的 `-emit-llvm` 行增加 `-fno-math-errno -fno-trapping-math`
2. **修改 CMakeLists.txt**：opt 管线前缀加 `-passes=mem2reg,function-attrs,`
3. **在 insert_cover_pass.cpp 中添加前置分析 pass**：
   - 遍历函数中所有 `BranchInst` → 递归做 use-def 纯度分析
   - 收集 pending PHI → 拓扑迭代解锁第二层
   - 对判为"可前置"的每条 `CmpInst`，从 use-def 图构建子 DAG → 序列化为字节码
   - 输出 `front_eval.bin` 到 `output/` 目录，与 `instrumentation_result.txt` 同路径
4. **在 pen_runtime.cpp / pen_runtime.h 中添加**：`evaluate_front_branches` 函数 + `front_eval` 数据结构 + 字节码解释器
5. **改造 compute_current_target_score**：`depth_gap = min(front_depth_gap, exec_depth_gap)`
6. **对全部 67 benchmark 重跑评估**，对比改造前后的覆盖率指标

---

## 7. 数据流总图

```
┌─────────────────────────────────────────────────────────────────┐
│                      编译时（一次）                               │
│                                                                   │
│   foo.c ──► clang(-fno-math-errno) ──► foo.bc                    │
│                                          │                        │
│                    ┌─────────────────────┘                        │
│                    ▼                                              │
│   ┌───────── mem2reg ────────► alloca 消去，暴露纯运算            │
│   │  ┌────── function-attrs ──► 自定义函数标注 readnone           │
│   │  │  ┌─── insert-cover ────► 分支插桩 + 前置分析 pass         │
│   │  │  │                         │                │              │
│   ▼  ▼  ▼                         ▼                ▼              │
│   instrumented.bc           instrumentation_result.txt  front_eval.bin │
│                                                                   │
├─────────────────────────────────────────────────────────────────┤
│                      运行时（每次候选输入）                        │
│                                                                   │
│   candidate_input (double[param_count])                           │
│          │                                                        │
│          ├──► evaluate_front_branches(front_eval.bin)             │
│          │       ↓ 写前置覆盖到位图                                │
│          │                                                        │
│          └──► execute_target(instrumented.bc 编译产物)             │
│                  ↓ __pen 写执行覆盖                                │
│                                                                   │
│   covered_bitmap ──► compute_score()                              │
│                        depth_gap = min(front, exec)               │
│                        score = depth_gap + d/(1+d)                │
└─────────────────────────────────────────────────────────────────┘
```
