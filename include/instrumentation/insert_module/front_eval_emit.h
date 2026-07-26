#pragma once

#include <llvm/BinaryFormat/Dwarf.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>

#include <cstdint>
#include <vector>

#include "instrumentation/insert_module/front_eval.h"

namespace front_eval {

void emit_front_eval_wrapper(
    llvm::Module& module,
    llvm::Function& target_function,
    llvm::DominatorTree& dom_tree,
    const std::vector<std::pair<llvm::CmpInst*, std::uint32_t>>& all_cmps,
    const std::vector<BranchAnalysisResult>& fe_results,
    AnalyzeContext& fe_ctx,
    std::uint32_t branch_count,
    bool emit_verify_globals
);

// Shared helpers used by front_eval_purity.cpp, front_eval_emit.cpp,
// and insert_cover_pass.cpp.

inline llvm::Value* strip_pointer(llvm::Value* ptr) {
    while (true) {
        if (auto* gep = llvm::dyn_cast<llvm::GetElementPtrInst>(ptr)) {
            ptr = gep->getPointerOperand();
        } else if (auto* bc = llvm::dyn_cast<llvm::BitCastInst>(ptr)) {
            ptr = bc->getOperand(0);
        } else if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
            ptr = gep_op->getPointerOperand();
        } else if (auto* bc_op = llvm::dyn_cast<llvm::BitCastOperator>(ptr)) {
            ptr = bc_op->getOperand(0);
        } else {
            break;
        }
    }
    return ptr;
}

inline bool is_pure_instruction_type(const llvm::Instruction* inst) {
    return llvm::isa<llvm::BinaryOperator>(inst) ||
           llvm::isa<llvm::CastInst>(inst) ||
           llvm::isa<llvm::SelectInst>(inst) ||
           llvm::isa<llvm::GetElementPtrInst>(inst) ||
           llvm::isa<llvm::ExtractValueInst>(inst) ||
           llvm::isa<llvm::ExtractElementInst>(inst) ||
           llvm::isa<llvm::InsertValueInst>(inst) ||
           llvm::isa<llvm::InsertElementInst>(inst) ||
           llvm::isa<llvm::ShuffleVectorInst>(inst) ||
           llvm::isa<llvm::FreezeInst>(inst) ||
           llvm::isa<llvm::CmpInst>(inst) ||
           llvm::isa<llvm::UnaryOperator>(inst);
}

inline llvm::DIType* unwrap_di_type(llvm::DIType* type) {
    while (auto* derived = llvm::dyn_cast_or_null<llvm::DIDerivedType>(type)) {
        type = derived->getBaseType();
    }
    return type;
}

inline std::vector<bool> load_unsigned_parameter_flags(const llvm::Function& function) {
    std::vector<bool> flags(function.arg_size(), false);
    const llvm::DISubprogram* sub = function.getSubprogram();
    if (!sub) return flags;
    const auto* sub_type = llvm::dyn_cast_or_null<llvm::DISubroutineType>(sub->getType());
    if (!sub_type) return flags;
    llvm::DITypeRefArray types = sub_type->getTypeArray();
    if (types.size() < function.arg_size() + 1) return flags;
    for (std::size_t i = 0; i < function.arg_size(); ++i) {
        auto* basic = llvm::dyn_cast_or_null<llvm::DIBasicType>(unwrap_di_type(types[i + 1]));
        if (!basic) continue;
        unsigned enc = basic->getEncoding();
        flags[i] = enc == llvm::dwarf::DW_ATE_unsigned ||
                   enc == llvm::dwarf::DW_ATE_unsigned_char;
    }
    return flags;
}

}  // namespace front_eval
