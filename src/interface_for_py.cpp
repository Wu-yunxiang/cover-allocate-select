#include <unordered_set>
#include <unordered_map>
#include <cmath>
#include <fstream>

#include "tree.h"

double __r; // 调用待测函数得到的距离
std::unordered_set<int> unexplored; //待覆盖的节点
int brCount; // 分支计数
int argCount; // 参数计数
int target; // 当前求解的目标节点
bool solver_mode; //迭代求解模式
bool generator_mode; //初始值生成评估模式

void load_instrumentation_meta() {
    std::ifstream metaInfo("output/instrumentation_meta.txt");
    metaInfo >> brCount >> argCount;
}

extern "C" void initialize_for_py() {
    load_instrumentation_meta();
    unexplored.clear();
    for (int i = 0; i < brCount * 2; ++i) {
        unexplored.insert(i);
    }
    load_tree_info(); // 加载树结构信息，必须在 load_instrumentation_meta 之后调用
}

extern "C" int get_brCount() {
    return brCount;
}

extern "C" int get_argCount() {
    return argCount;
}

extern "C" int get_target() {
    return target;
}

extern "C" double get_r() {
    return __r;
}

extern "C" int nExplored(){
    return brCount * 2 - unexplored.size();
}

extern "C" int finish_sample() {
    if(isSelfMode) {
        /*if(conds_satisfied_max_sample < conds_satisfied_max_seed) {
            __r = INITIAL_R;
        }else{
            conds_satisfied_max_seed = conds_satisfied_max_sample;
        }*/
        //__r = INITIAL_R * (node_prefix[target].size() - conds_satisfied_max_sample) + std::fmin(INITIAL_R - 1, __r);
        __r = (node_prefix[target].size() - conds_satisfied_max_sample) + __r/(__r+1);
        //__r = INITIAL_R;
    }
    else if(!isGetBase) {
        update_sample();
    }
    
    int flags = 0;
    if (is_efc) { // py接收后更新python的seeds数组,seedId和py端对应因此不需要传递
        flags |= 1;
        efc_seed_count++;
    }
    if (explored.find(target) != explored.end()) {
        flags |= 2;
    }
    if (nExplored() >= brCount * 2) {
        flags |= 4;
    }

    return flags;
}

void initial_sample(){
    __r = INITIAL_R;
    is_efc = false;

    temporary_r_for_unexplored.clear();
    temporary_start_for_unexplored.clear();
    conds_satisfied_last.clear();
    conds_satisfied_max_sample_for_unexplored.clear();

    if (isSelfMode) {
        return;
    }
    if (isGetBase) {
        base_r_for_unexplored.clear();
    } else {
        delta_r_for_unexplored.clear();
    }
}

extern "C" void begin_self_phase() {
    isSelfMode = true;
    conds_satisfied_max_sample = 0;
    newly_covered_count = 0; // 重置新覆盖计数
    initial_sample();
}

extern "C" void begin_base_phase() {
    isSelfMode = false;
    isGetBase = true;
    gradient_score_sum.clear();
    seedId_base = efc_seed_count;
    initial_sample();
}

extern "C" void begin_delta_phase() {
    isSelfMode = false;
    isGetBase = false;
    initial_sample();
}

void update(){

}
