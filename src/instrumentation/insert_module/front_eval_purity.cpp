#include "instrumentation/insert_module/front_eval.h"
#include "instrumentation/insert_module/front_eval_emit.h"

#include <llvm/IR/Attributes.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>

namespace front_eval {

namespace {

// Check the GEP indices of a pointer operand for purity.
// Walks through GEP/BitCast chain from `ptr` (exclusive) to `base` (inclusive),
// checking every non-pointer operand recursively.
// Returns Impure if any index is impure, Pure if all are pure.
Purity check_gep_indices_purity(
    llvm::Value* ptr,
    llvm::Value* base,
    AnalyzeContext& ctx,
    std::set<llvm::Value*>& visited,
    std::size_t depth
) {
    while (ptr != base) {
        if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
            for (unsigned i = 1; i < gep_op->getNumOperands(); ++i) {
                Purity p = check_value_purity(
                    gep_op->getOperand(i), ctx, visited, depth + 1);
                if (p != Purity::Pure) return p;
            }
            ptr = gep_op->getPointerOperand();
        } else if (auto* bc = llvm::dyn_cast<llvm::BitCastInst>(ptr)) {
            ptr = bc->getOperand(0);
        } else if (auto* bc_op = llvm::dyn_cast<llvm::BitCastOperator>(ptr)) {
            ptr = bc_op->getOperand(0);
        } else {
            break;
        }
    }
    return Purity::Pure;
}

// Recursively check whether a function's body is side-effect-free
// (readnone).  Returns true when every store targets a local alloca,
// every load reads from a local alloca or a constant global, every
// call transitively satisfies the same criteria, and no other
// side-effecting instruction (atomics, fences, invokes, va_arg) exists.
//
// Known limitation: the cycle guard returns false for recursive call
// graphs, so a recursive pure function (e.g. recursive factorial) is
// conservatively rejected.  This is acceptable for the benchmark suite
// (fdlibm, SV-Benchmarks) which does not contain recursive helpers.
bool check_callee_readnone(llvm::Function* callee, std::set<llvm::Function*>& visited) {
    if (!callee) return false;
    if (callee->isDeclaration()) {
        return callee->hasFnAttribute(llvm::Attribute::ReadNone) ||
               callee->doesNotAccessMemory() ||
               callee->isIntrinsic();
    }
    if (callee->hasFnAttribute(llvm::Attribute::ReadNone)) return true;
    if (callee->doesNotAccessMemory()) return true;
    if (visited.count(callee)) return false;
    visited.insert(callee);

    for (llvm::BasicBlock& bb : *callee) {
        for (llvm::Instruction& inst : bb) {
            if (llvm::isa<llvm::StoreInst>(&inst)) {
                auto* store = llvm::cast<llvm::StoreInst>(&inst);
                if (store->isVolatile()) {
                    visited.erase(callee);
                    return false;
                }
                llvm::Value* base = strip_pointer(store->getPointerOperand());
                if (!llvm::isa<llvm::AllocaInst>(base)) {
                    visited.erase(callee);
                    return false;
                }
                continue;
            }
            if (auto* call = llvm::dyn_cast<llvm::CallInst>(&inst)) {
                if (!check_callee_readnone(call->getCalledFunction(), visited)) {
                    visited.erase(callee);
                    return false;
                }
                continue;
            }
            if (auto* load = llvm::dyn_cast<llvm::LoadInst>(&inst)) {
                if (load->isVolatile()) {
                    visited.erase(callee);
                    return false;
                }
                llvm::Value* base = strip_pointer(load->getPointerOperand());
                if (auto* gv = llvm::dyn_cast<llvm::GlobalVariable>(base)) {
                    if (!gv->isConstant()) {
                        visited.erase(callee);
                        return false;
                    }
                } else if (!llvm::isa<llvm::AllocaInst>(base)) {
                    visited.erase(callee);
                    return false;
                }
                continue;
            }
            // Reject any other instruction with side effects or that
            // may access memory outside the patterns above.
            if (llvm::isa<llvm::InvokeInst>(&inst) ||
                llvm::isa<llvm::CallBrInst>(&inst) ||
                llvm::isa<llvm::AtomicRMWInst>(&inst) ||
                llvm::isa<llvm::AtomicCmpXchgInst>(&inst) ||
                llvm::isa<llvm::FenceInst>(&inst) ||
                llvm::isa<llvm::VAArgInst>(&inst)) {
                visited.erase(callee);
                return false;
            }
        }
    }
    // Erase on success so that diamond call graphs (A→B→D, A→C→D)
    // do not falsely reject D as impure on the second encounter.
    visited.erase(callee);
    return true;
}

// Compute the set of blocks reachable from the function entry without
// passing through any block that contains a store to the given alloca.
// A load in an "unsafe" block (and without a same-block preceding store)
// may read uninitialized memory.
//
// Forward DFS from entry: O(|blocks|) per alloca, cached in ctx.
std::set<llvm::BasicBlock*> compute_unsafe_blocks(
    llvm::AllocaInst* alloca,
    const std::set<llvm::Value*>& derived_ptrs,
    llvm::Function& function
) {
    std::set<llvm::BasicBlock*> store_blocks;
    for (llvm::Value* ptr : derived_ptrs) {
        for (llvm::User* user : ptr->users()) {
            if (auto* store = llvm::dyn_cast<llvm::StoreInst>(user)) {
                if (store->getPointerOperand() == ptr) {
                    store_blocks.insert(store->getParent());
                }
            }
        }
    }

    std::set<llvm::BasicBlock*> unsafe_blocks;
    std::vector<llvm::BasicBlock*> work_stack;
    work_stack.push_back(&function.getEntryBlock());
    while (!work_stack.empty()) {
        llvm::BasicBlock* current = work_stack.back();
        work_stack.pop_back();
        if (unsafe_blocks.count(current)) continue;
        if (store_blocks.count(current)) continue;
        unsafe_blocks.insert(current);

        llvm::Instruction* terminator = current->getTerminator();
        if (auto* branch = llvm::dyn_cast<llvm::BranchInst>(terminator)) {
            for (unsigned i = 0; i < branch->getNumSuccessors(); ++i)
                work_stack.push_back(branch->getSuccessor(i));
        } else if (auto* sw = llvm::dyn_cast<llvm::SwitchInst>(terminator)) {
            for (unsigned i = 0; i < sw->getNumSuccessors(); ++i)
                work_stack.push_back(sw->getSuccessor(i));
        } else if (auto* ibr = llvm::dyn_cast<llvm::IndirectBrInst>(terminator)) {
            for (unsigned i = 0; i < ibr->getNumDestinations(); ++i)
                work_stack.push_back(ibr->getDestination(i));
        }
    }
    return unsafe_blocks;
}

// Check that every CFG path from entry to the load's block passes
// through at least one store to the alloca.  Uses a cached forward-DFS
// result per alloca for O(1) amortised lookup.
bool alloca_all_paths_have_store(
    llvm::AllocaInst* alloca,
    llvm::LoadInst* load,
    const std::set<llvm::Value*>& derived_ptrs,
    AnalyzeContext& ctx
) {
    // Fast path: same-block store before the load.
    llvm::BasicBlock* load_block = load->getParent();
    for (llvm::Instruction& inst : *load_block) {
        if (&inst == load) break;
        if (auto* store = llvm::dyn_cast<llvm::StoreInst>(&inst)) {
            llvm::Value* store_base = strip_pointer(store->getPointerOperand());
            if (store_base == alloca) return true;
            for (llvm::Value* ptr : derived_ptrs) {
                if (store->getPointerOperand() == ptr) return true;
            }
        }
    }

    // Get or compute cached unsafe-blocks set for this alloca.
    auto it = ctx.alloca_unsafe_blocks_cache.find(alloca);
    if (it == ctx.alloca_unsafe_blocks_cache.end()) {
        it = ctx.alloca_unsafe_blocks_cache.emplace(
            alloca, compute_unsafe_blocks(alloca, derived_ptrs, ctx.function)
        ).first;
    }

    // If load_block is unsafe, there is a store-free path to it.
    return !it->second.count(load_block);
}

}  // namespace

void collect_derived_pointers(llvm::Value* ptr, std::set<llvm::Value*>& collected) {
    if (collected.count(ptr)) return;
    collected.insert(ptr);
    for (llvm::User* user : ptr->users()) {
        if (llvm::isa<llvm::BitCastInst>(user) ||
            llvm::isa<llvm::GetElementPtrInst>(user)) {
            collect_derived_pointers(user, collected);
        }
    }
}

bool check_no_escape(llvm::AllocaInst* alloca) {
    std::set<llvm::Value*> derived;
    collect_derived_pointers(alloca, derived);

    for (llvm::Value* ptr : derived) {
        for (llvm::User* user : ptr->users()) {
            if (!llvm::isa<llvm::Instruction>(user)) continue;
            if (llvm::isa<llvm::LoadInst>(user)) continue;
            if (llvm::isa<llvm::BitCastInst>(user)) continue;
            if (llvm::isa<llvm::GetElementPtrInst>(user)) continue;
            if (auto* store = llvm::dyn_cast<llvm::StoreInst>(user)) {
                if (store->getValueOperand() == ptr) return false;
                continue;
            }
            auto* inst = llvm::cast<llvm::Instruction>(user);
            if (inst->isDebugOrPseudoInst()) continue;
            if (auto* call = llvm::dyn_cast<llvm::CallInst>(inst)) {
                auto* callee = call->getCalledFunction();
                if (callee && callee->isIntrinsic()) {
                    unsigned iid = callee->getIntrinsicID();
                    if (iid == llvm::Intrinsic::lifetime_start ||
                        iid == llvm::Intrinsic::lifetime_end ||
                        iid == llvm::Intrinsic::invariant_start ||
                        iid == llvm::Intrinsic::invariant_end)
                        continue;
                }
                return false;
            }
            return false;
        }
    }
    return true;
}

bool alloca_all_stores_pure(
    llvm::AllocaInst* alloca,
    const std::set<llvm::Value*>& derived_ptrs,
    AnalyzeContext& ctx
) {
    ctx.assumed_pure_allocas.insert(alloca);
    bool all_pure = true;
    for (llvm::Value* ptr : derived_ptrs) {
        for (llvm::User* user : ptr->users()) {
            if (auto* store = llvm::dyn_cast<llvm::StoreInst>(user)) {
                if (store->getPointerOperand() == ptr) {
                    // Check the stored value for purity.
                    llvm::Value* stored_val = store->getValueOperand();
                    std::set<llvm::Value*> store_visited;
                    Purity p = check_value_purity(stored_val, ctx, store_visited, 0);
                    if (p != Purity::Pure) {
                        all_pure = false;
                        break;
                    }
                    // Check the store's GEP indices for purity.
                    // If the store targets a GEP of the alloca (e.g.
                    // arr[i] = val where i depends on an impure value),
                    // the alloca's memory state is not purely determined
                    // by parameters.
                    llvm::Value* store_base = strip_pointer(store->getPointerOperand());
                    if (store->getPointerOperand() != store_base) {
                        std::set<llvm::Value*> idx_visited;
                        Purity ip = check_gep_indices_purity(
                            store->getPointerOperand(), store_base,
                            ctx, idx_visited, 0);
                        if (ip != Purity::Pure) {
                            all_pure = false;
                            break;
                        }
                    }
                }
            }
        }
        if (!all_pure) break;
    }
    ctx.assumed_pure_allocas.erase(alloca);
    return all_pure;
}

Purity check_value_purity(
    llvm::Value* value,
    AnalyzeContext& ctx,
    std::set<llvm::Value*>& visited,
    std::size_t depth
) {
    if (depth > ctx.max_depth) return Purity::Impure;
    if (visited.count(value)) return Purity::Impure;
    visited.insert(value);

    if (llvm::isa<llvm::Argument>(value)) {
        visited.erase(value);
        return Purity::Pure;
    }
    if (llvm::isa<llvm::Constant>(value)) {
        visited.erase(value);
        return Purity::Pure;
    }

    if (auto* phi = llvm::dyn_cast<llvm::PHINode>(value)) {
        // Only 2-way PHIs can be converted to select in the wrapper.
        // 3+ way PHIs are conservatively rejected to keep P(f) report
        // consistent with actual __front_eval behavior.
        if (phi->getNumIncomingValues() != 2) {
            visited.erase(value);
            return Purity::PendingPhi;
        }
        if (ctx.resolved_phis.count(phi) ||
            ctx.assumed_resolved_phis.count(phi)) {
            for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
                Purity p = check_value_purity(
                    phi->getIncomingValue(i), ctx, visited, depth + 1);
                if (p != Purity::Pure) {
                    visited.erase(value);
                    return p;
                }
            }
            visited.erase(value);
            return Purity::Pure;
        }
        visited.erase(value);
        return Purity::PendingPhi;
    }

    if (auto* load = llvm::dyn_cast<llvm::LoadInst>(value)) {
        if (load->isVolatile()) {
            visited.erase(value);
            return Purity::Impure;
        }
        llvm::Value* base = strip_pointer(load->getPointerOperand());

        if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(base)) {
            if (ctx.assumed_pure_allocas.count(alloca) ||
                ctx.verified_pure_allocas.count(alloca)) {
                visited.erase(value);
                return Purity::Pure;
            }
            if (!check_no_escape(alloca)) {
                visited.erase(value);
                return Purity::Impure;
            }
            // Reject loads from composite-type allocas (arrays, structs).
            // The path-mandatory store check operates at alloca granularity
            // and cannot distinguish per-offset initialization.  For scalar
            // allocas (the common fdlibm pattern: alloca double accessed
            // via GEP for high/low 32 bits), store double covers all 8
            // bytes so the check is exact.  For arrays/structs, a store to
            // arr[0] would incorrectly protect a load from arr[1].
            // Conservative rejection is sound; precise per-offset tracking
            // would require a byte-level memory model.
            if (alloca->getAllocatedType()->isArrayTy() ||
                alloca->getAllocatedType()->isStructTy()) {
                visited.erase(value);
                return Purity::Impure;
            }
            std::set<llvm::Value*> derived;
            collect_derived_pointers(alloca, derived);
            if (!alloca_all_stores_pure(alloca, derived, ctx)) {
                visited.erase(value);
                return Purity::Impure;
            }
            // Path-mandatory store: verify that every CFG path from
            // entry to this load passes through at least one store to
            // the alloca.  Without this check, a load of an
            // uninitialized variable would be incorrectly treated as
            // pure (returning undef/poison instead of the actual
            // runtime value).
            if (!alloca_all_paths_have_store(alloca, load, derived, ctx)) {
                visited.erase(value);
                return Purity::Impure;
            }
            // All checks passed — cache the result so subsequent
            // encounters of loads from this alloca skip the full
            // recursive analysis (critical for performance during the
            // greatest-fixed-point PHI resolution phase).
            ctx.verified_pure_allocas.insert(alloca);
            // Check the load's own GEP indices for purity.  If the
            // load reads from a GEP of the alloca (e.g. arr[i]) and
            // the index i depends on an impure value, the loaded
            // value is not purely determined by parameters.
            if (load->getPointerOperand() != base) {
                Purity ip = check_gep_indices_purity(
                    load->getPointerOperand(), base, ctx, visited, depth + 1);
                if (ip != Purity::Pure) {
                    visited.erase(value);
                    return ip;
                }
            }
            visited.erase(value);
            return Purity::Pure;
        }

        if (auto* gv = llvm::dyn_cast<llvm::GlobalVariable>(base)) {
            if (gv->isConstant()) {
                if (load->getPointerOperand() != base) {
                    Purity ip = check_gep_indices_purity(
                        load->getPointerOperand(), base, ctx, visited, depth + 1);
                    if (ip != Purity::Pure) {
                        visited.erase(value);
                        return ip;
                    }
                }
                visited.erase(value);
                return Purity::Pure;
            }
        }
        visited.erase(value);
        return Purity::Impure;
    }

    if (auto* call = llvm::dyn_cast<llvm::CallInst>(value)) {
        llvm::Function* callee = call->getCalledFunction();
        if (!callee) {
            visited.erase(value);
            return Purity::Impure;
        }
        bool is_readnone = callee->hasFnAttribute(llvm::Attribute::ReadNone) ||
                           callee->doesNotAccessMemory() ||
                           callee->isIntrinsic();
        if (!is_readnone) {
            if (ctx.pure_functions.count(callee)) {
                is_readnone = true;
            } else {
                std::set<llvm::Function*> visited_funcs;
                if (check_callee_readnone(callee, visited_funcs)) {
                    ctx.pure_functions.insert(callee);
                    is_readnone = true;
                }
            }
        }
        if (!is_readnone) {
            visited.erase(value);
            return Purity::Impure;
        }
        for (unsigned i = 0; i < call->getNumOperands() - 1; ++i) {
            Purity p = check_value_purity(
                call->getArgOperand(i), ctx, visited, depth + 1);
            if (p != Purity::Pure) {
                visited.erase(value);
                return p;
            }
        }
        visited.erase(value);
        return Purity::Pure;
    }

    if (auto* inst = llvm::dyn_cast<llvm::Instruction>(value)) {
        if (is_pure_instruction_type(inst)) {
            for (unsigned i = 0; i < inst->getNumOperands(); ++i) {
                Purity p = check_value_purity(
                    inst->getOperand(i), ctx, visited, depth + 1);
                if (p != Purity::Pure) {
                    visited.erase(value);
                    return p;
                }
            }
            visited.erase(value);
            return Purity::Pure;
        }
    }

    visited.erase(value);
    return Purity::Impure;
}

void resolve_phis(AnalyzeContext& ctx) {
    bool changed = true;
    while (changed) {
        changed = false;
        for (llvm::BasicBlock& bb : ctx.function) {
            for (llvm::Instruction& inst : bb) {
                auto* phi = llvm::dyn_cast<llvm::PHINode>(&inst);
                if (!phi) continue;
                if (ctx.resolved_phis.count(phi)) continue;
                // Only resolve 2-way PHIs — 3+ way PHIs cannot be
                // converted to select in the wrapper.
                if (phi->getNumIncomingValues() != 2) continue;

                bool all_incoming_ok = true;
                ctx.assumed_resolved_phis.insert(phi);
                for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
                    llvm::Value* incoming = phi->getIncomingValue(i);
                    if (incoming == phi) continue;
                    std::set<llvm::Value*> visited;
                    Purity p = check_value_purity(
                        incoming, ctx, visited, 0);
                    if (p != Purity::Pure) {
                        all_incoming_ok = false;
                        break;
                    }
                }
                ctx.assumed_resolved_phis.erase(phi);

                if (all_incoming_ok) {
                    bool has_self_ref = false;
                    for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
                        if (phi->getIncomingValue(i) == phi) {
                            has_self_ref = true;
                            break;
                        }
                    }
                    if (!has_self_ref) {
                        ctx.resolved_phis.insert(phi);
                        changed = true;
                    }
                }
            }
        }
    }

    // Greatest fixed-point: assume all remaining unresolved PHIs are
    // resolved, then eliminate those that are still impure under this
    // assumption.  This handles PHI↔alloca cross-cycles where a PHI's
    // incoming value flows through a store to an alloca whose load feeds
    // another PHI in the same cycle.
    std::set<llvm::PHINode*> rejected_phis;
    changed = true;
    while (changed) {
        changed = false;
        // Clear verified_pure_allocas: results from the previous GFP
        // iteration may have been computed under assumed-resolved PHIs
        // that have since been rejected.  Re-checking from scratch
        // ensures correctness when a PHI↔alloca cycle contains a
        // genuinely impure PHI that gets rejected mid-iteration.
        ctx.verified_pure_allocas.clear();
        std::vector<llvm::PHINode*> unresolved;
        for (llvm::BasicBlock& bb : ctx.function) {
            for (llvm::Instruction& inst : bb) {
                if (auto* phi = llvm::dyn_cast<llvm::PHINode>(&inst)) {
                    if (!ctx.resolved_phis.count(phi) &&
                        !ctx.assumed_resolved_phis.count(phi) &&
                        !rejected_phis.count(phi) &&
                        phi->getNumIncomingValues() == 2) {
                        bool has_self_ref = false;
                        for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
                            if (phi->getIncomingValue(i) == phi) {
                                has_self_ref = true;
                                break;
                            }
                        }
                        if (!has_self_ref) {
                            unresolved.push_back(phi);
                        }
                    }
                }
            }
        }

        if (unresolved.empty()) break;

        for (llvm::PHINode* phi : unresolved) {
            ctx.assumed_resolved_phis.insert(phi);
        }

        std::set<llvm::PHINode*> to_remove;
        for (llvm::PHINode* phi : unresolved) {
            bool all_incoming_ok = true;
            for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
                llvm::Value* incoming = phi->getIncomingValue(i);
                if (incoming == phi) continue;
                std::set<llvm::Value*> visited;
                Purity p = check_value_purity(
                    incoming, ctx, visited, 0);
                if (p != Purity::Pure) {
                    all_incoming_ok = false;
                    break;
                }
            }
            if (!all_incoming_ok) {
                to_remove.insert(phi);
            }
        }

        for (llvm::PHINode* phi : to_remove) {
            ctx.assumed_resolved_phis.erase(phi);
            rejected_phis.insert(phi);
        }

        if (!to_remove.empty()) {
            changed = true;
        }
    }

    // Merge assumed_resolved_phis into resolved_phis
    for (llvm::PHINode* phi : ctx.assumed_resolved_phis) {
        ctx.resolved_phis.insert(phi);
    }
    ctx.assumed_resolved_phis.clear();
}

namespace {

void collect_arg_deps(
    llvm::Value* value,
    AnalyzeContext& ctx,
    std::set<llvm::Value*>& visited,
    std::set<std::uint32_t>& args
);

// Trace GEP indices of a pointer operand for argument dependencies.
// Walks through GEP/BitCast chain from `ptr` (exclusive) to `base` (inclusive),
// collecting argument dependencies from every non-pointer operand.
void collect_gep_index_arg_deps(
    llvm::Value* ptr,
    llvm::Value* base,
    AnalyzeContext& ctx,
    std::set<llvm::Value*>& visited,
    std::set<std::uint32_t>& args
) {
    while (ptr != base) {
        if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
            for (unsigned i = 1; i < gep_op->getNumOperands(); ++i) {
                collect_arg_deps(gep_op->getOperand(i), ctx, visited, args);
            }
            ptr = gep_op->getPointerOperand();
        } else if (auto* bc = llvm::dyn_cast<llvm::BitCastInst>(ptr)) {
            ptr = bc->getOperand(0);
        } else if (auto* bc_op = llvm::dyn_cast<llvm::BitCastOperator>(ptr)) {
            ptr = bc_op->getOperand(0);
        } else {
            break;
        }
    }
}

void collect_arg_deps(
    llvm::Value* value,
    AnalyzeContext& ctx,
    std::set<llvm::Value*>& visited,
    std::set<std::uint32_t>& args
) {
    if (visited.count(value)) return;
    visited.insert(value);

    if (auto* arg = llvm::dyn_cast<llvm::Argument>(value)) {
        args.insert(static_cast<std::uint32_t>(arg->getArgNo()));
        return;
    }
    if (llvm::isa<llvm::Constant>(value)) return;

    if (auto* load = llvm::dyn_cast<llvm::LoadInst>(value)) {
        llvm::Value* base = strip_pointer(load->getPointerOperand());
        if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(base)) {
            std::set<llvm::Value*> derived;
            collect_derived_pointers(alloca, derived);
            for (llvm::Value* ptr : derived) {
                for (llvm::User* user : ptr->users()) {
                    if (auto* store = llvm::dyn_cast<llvm::StoreInst>(user)) {
                        if (store->getPointerOperand() == ptr) {
                            // Trace the stored value.
                            collect_arg_deps(store->getValueOperand(), ctx, visited, args);
                            // Trace the store's GEP indices.
                            llvm::Value* store_base = strip_pointer(store->getPointerOperand());
                            if (store->getPointerOperand() != store_base) {
                                collect_gep_index_arg_deps(
                                    store->getPointerOperand(), store_base,
                                    ctx, visited, args);
                            }
                        }
                    }
                }
            }
            // Trace the load's own GEP indices.
            if (load->getPointerOperand() != base) {
                collect_gep_index_arg_deps(
                    load->getPointerOperand(), base, ctx, visited, args);
            }
        } else if (auto* gv = llvm::dyn_cast<llvm::GlobalVariable>(base)) {
            if (gv->isConstant()) {
                if (load->getPointerOperand() != base) {
                    collect_gep_index_arg_deps(
                        load->getPointerOperand(), base, ctx, visited, args);
                }
            }
        }
        return;
    }

    if (auto* call = llvm::dyn_cast<llvm::CallInst>(value)) {
        for (unsigned i = 0; i < call->getNumOperands() - 1; ++i) {
            collect_arg_deps(call->getArgOperand(i), ctx, visited, args);
        }
        return;
    }

    if (auto* phi = llvm::dyn_cast<llvm::PHINode>(value)) {
        for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i) {
            collect_arg_deps(phi->getIncomingValue(i), ctx, visited, args);
        }
        return;
    }

    if (auto* inst = llvm::dyn_cast<llvm::Instruction>(value)) {
        for (unsigned i = 0; i < inst->getNumOperands(); ++i) {
            collect_arg_deps(inst->getOperand(i), ctx, visited, args);
        }
        return;
    }
}

}  // namespace

std::uint64_t compute_own_numerical_deps(
    llvm::CmpInst* cmp,
    AnalyzeContext& ctx
) {
    std::set<std::uint32_t> args;
    std::set<llvm::Value*> visited;
    collect_arg_deps(cmp->getOperand(0), ctx, visited, args);
    collect_arg_deps(cmp->getOperand(1), ctx, visited, args);

    std::uint64_t mask = 0;
    for (std::uint32_t arg_idx : args) {
        if (arg_idx < 64) {
            mask |= (1ULL << arg_idx);
        }
    }
    return mask;
}

std::vector<BranchAnalysisResult> analyze_all_branches(
    const std::vector<std::pair<llvm::CmpInst*, std::uint32_t>>& cmps,
    AnalyzeContext& ctx
) {
    std::vector<BranchAnalysisResult> results;
    results.reserve(cmps.size());

    for (const auto& [cmp, br_id] : cmps) {
        (void)br_id;
        BranchAnalysisResult result;

        std::set<llvm::Value*> visited_lhs, visited_rhs;
        Purity p_lhs = check_value_purity(cmp->getOperand(0), ctx, visited_lhs, 0);
        Purity p_rhs = check_value_purity(cmp->getOperand(1), ctx, visited_rhs, 0);

        bool lhs_ok = (p_lhs == Purity::Pure);
        bool rhs_ok = (p_rhs == Purity::Pure);

        if (lhs_ok && rhs_ok) {
            result.is_front_evaluable = true;
            result.layer = 1;
        }

        result.own_numerical_deps = compute_own_numerical_deps(cmp, ctx);
        results.push_back(result);
    }

    return results;
}

}  // namespace front_eval
