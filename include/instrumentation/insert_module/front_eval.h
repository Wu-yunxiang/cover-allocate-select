#pragma once

#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>

#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace front_eval {

enum class Purity {
    Pure,
    Impure,
    PendingPhi
};

struct BranchAnalysisResult {
    bool is_front_evaluable = false;
    int layer = 0;
    std::uint64_t own_numerical_deps = 0;
};

struct AnalyzeContext {
    llvm::Function& function;
    std::set<llvm::Function*> pure_functions;
    std::set<llvm::PHINode*> resolved_phis;
    std::set<llvm::PHINode*> assumed_resolved_phis;
    std::set<llvm::AllocaInst*> assumed_pure_allocas;
    std::map<llvm::AllocaInst*, std::set<llvm::BasicBlock*>> alloca_unsafe_blocks_cache;
    std::set<llvm::AllocaInst*> verified_pure_allocas;
    std::size_t max_depth = 256;
};

Purity check_value_purity(
    llvm::Value* value,
    AnalyzeContext& ctx,
    std::set<llvm::Value*>& visited,
    std::size_t depth
);

void collect_derived_pointers(
    llvm::Value* ptr,
    std::set<llvm::Value*>& collected
);

bool check_no_escape(llvm::AllocaInst* alloca);

bool alloca_all_stores_pure(
    llvm::AllocaInst* alloca,
    const std::set<llvm::Value*>& derived_ptrs,
    AnalyzeContext& ctx
);

void resolve_phis(AnalyzeContext& ctx);

std::uint64_t compute_own_numerical_deps(
    llvm::CmpInst* cmp,
    AnalyzeContext& ctx
);

std::vector<BranchAnalysisResult> analyze_all_branches(
    const std::vector<std::pair<llvm::CmpInst*, std::uint32_t>>& cmps,
    AnalyzeContext& ctx
);

}  // namespace front_eval
