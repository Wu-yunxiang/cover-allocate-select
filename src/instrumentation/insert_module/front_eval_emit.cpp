#include "instrumentation/insert_module/front_eval_emit.h"
#include "instrumentation/insert_module/cmp_encoding.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>

#include <functional>
#include <set>
#include <map>
#include <vector>

namespace front_eval {

namespace {

llvm::CmpInst* find_phi_selector(llvm::PHINode* phi, llvm::DominatorTree& dom_tree) {
    if (phi->getNumIncomingValues() != 2) return nullptr;
    llvm::BasicBlock* bb0 = phi->getIncomingBlock(0);
    llvm::BasicBlock* bb1 = phi->getIncomingBlock(1);
    llvm::BasicBlock* common = dom_tree.findNearestCommonDominator(bb0, bb1);
    if (!common) return nullptr;
    auto* term = llvm::dyn_cast<llvm::BranchInst>(common->getTerminator());
    if (!term || !term->isConditional()) return nullptr;
    auto* cmp = llvm::dyn_cast<llvm::CmpInst>(term->getCondition());
    if (!cmp) return nullptr;
    return cmp;
}

bool phi_incoming_is_true_side(llvm::PHINode* phi, llvm::DominatorTree& dom_tree) {
    if (phi->getNumIncomingValues() != 2) return false;
    llvm::BasicBlock* bb0 = phi->getIncomingBlock(0);
    llvm::BasicBlock* bb1 = phi->getIncomingBlock(1);
    llvm::BasicBlock* common = dom_tree.findNearestCommonDominator(bb0, bb1);
    if (!common) return false;
    auto* term = llvm::dyn_cast<llvm::BranchInst>(common->getTerminator());
    if (!term || !term->isConditional()) return false;
    llvm::BasicBlock* true_succ = term->getSuccessor(0);
    return dom_tree.dominates(true_succ, bb0);
}

void collect_dag(
    llvm::Value* value,
    AnalyzeContext& ctx,
    std::set<llvm::Value*>& visited,
    std::set<llvm::Instruction*>& dag,
    std::set<llvm::AllocaInst*>& relevant_allocas,
    llvm::DominatorTree& dom_tree
) {
    if (visited.count(value)) return;
    visited.insert(value);

    if (llvm::isa<llvm::Argument>(value) || llvm::isa<llvm::Constant>(value)) return;

    if (auto* phi = llvm::dyn_cast<llvm::PHINode>(value)) {
        // Only collect 2-way PHIs — 3+ way PHIs cannot be converted
        // to select in the wrapper and would create dead DAG entries.
        if (ctx.resolved_phis.count(phi) && phi->getNumIncomingValues() == 2) {
            dag.insert(phi);
            for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
                collect_dag(phi->getIncomingValue(i), ctx, visited, dag, relevant_allocas, dom_tree);
            auto* selector = find_phi_selector(phi, dom_tree);
            if (selector) {
                dag.insert(selector);
                collect_dag(selector->getOperand(0), ctx, visited, dag, relevant_allocas, dom_tree);
                collect_dag(selector->getOperand(1), ctx, visited, dag, relevant_allocas, dom_tree);
            }
        }
        return;
    }

    if (auto* load = llvm::dyn_cast<llvm::LoadInst>(value)) {
        if (load->isVolatile()) return;
        llvm::Value* base = strip_pointer(load->getPointerOperand());
        if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(base)) {
            relevant_allocas.insert(alloca);
            dag.insert(load);
            std::set<llvm::Value*> derived;
            collect_derived_pointers(alloca, derived);
            for (llvm::Value* ptr : derived) {
                for (llvm::User* user : ptr->users()) {
                    if (auto* store = llvm::dyn_cast<llvm::StoreInst>(user)) {
                        if (store->getPointerOperand() == ptr) {
                            dag.insert(store);
                            collect_dag(store->getValueOperand(), ctx, visited, dag, relevant_allocas, dom_tree);
                        }
                    }
                }
            }
            if (load->getPointerOperand() != base) {
                llvm::Value* ptr = load->getPointerOperand();
                while (ptr != base) {
                    if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
                        for (unsigned i = 1; i < gep_op->getNumOperands(); ++i)
                            collect_dag(gep_op->getOperand(i), ctx, visited, dag, relevant_allocas, dom_tree);
                        ptr = gep_op->getPointerOperand();
                    } else if (auto* bc = llvm::dyn_cast<llvm::BitCastInst>(ptr)) {
                        ptr = bc->getOperand(0);
                    } else break;
                }
            }
        }
        // Also handle const-global loads (not from alloca).
        if (auto* gv = llvm::dyn_cast<llvm::GlobalVariable>(base)) {
            if (gv->isConstant()) {
                dag.insert(load);
                if (load->getPointerOperand() != base) {
                    llvm::Value* ptr = load->getPointerOperand();
                    while (ptr != base) {
                        if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
                            for (unsigned i = 1; i < gep_op->getNumOperands(); ++i)
                                collect_dag(gep_op->getOperand(i), ctx, visited, dag, relevant_allocas, dom_tree);
                            ptr = gep_op->getPointerOperand();
                        } else if (auto* bc = llvm::dyn_cast<llvm::BitCastInst>(ptr)) {
                            ptr = bc->getOperand(0);
                        } else if (auto* bc_op = llvm::dyn_cast<llvm::BitCastOperator>(ptr)) {
                            ptr = bc_op->getOperand(0);
                        } else break;
                    }
                }
            }
        }
        return;
    }

    if (auto* store = llvm::dyn_cast<llvm::StoreInst>(value)) {
        return;
    }

    if (auto* call = llvm::dyn_cast<llvm::CallInst>(value)) {
        dag.insert(call);
        for (unsigned i = 0; i < call->getNumOperands() - 1; ++i)
            collect_dag(call->getArgOperand(i), ctx, visited, dag, relevant_allocas, dom_tree);
        return;
    }

    if (auto* inst = llvm::dyn_cast<llvm::Instruction>(value)) {
        if (is_pure_instruction_type(inst)) {
            dag.insert(inst);
            for (unsigned i = 0; i < inst->getNumOperands(); ++i)
                collect_dag(inst->getOperand(i), ctx, visited, dag, relevant_allocas, dom_tree);
        }
        return;
    }
}

llvm::Value* convert_operand_to_double(
    llvm::IRBuilder<>& builder,
    llvm::Value* operand,
    std::uint32_t cmp_id
) {
    llvm::Type* ty = operand->getType();
    if (ty->isDoubleTy()) return operand;
    if (ty->isFloatTy()) return builder.CreateFPExt(operand, builder.getDoubleTy());
    if (ty->isIntegerTy()) {
        if (cmp_encoding::is_unsigned_icmp(cmp_id))
            return builder.CreateUIToFP(operand, builder.getDoubleTy());
        return builder.CreateSIToFP(operand, builder.getDoubleTy());
    }
    return nullptr;
}

llvm::Value* build_wrapper_param(
    llvm::IRBuilder<>& builder,
    llvm::Value* input_double,
    llvm::Type* param_type,
    bool is_unsigned
) {
    if (param_type->isDoubleTy()) return input_double;
    if (param_type->isFloatTy()) return builder.CreateFPTrunc(input_double, param_type);
    if (param_type->isIntegerTy(1))
        return builder.CreateFCmpONE(input_double, llvm::ConstantFP::get(builder.getDoubleTy(), 0.0));
    if (param_type->isIntegerTy()) {
        if (is_unsigned) return builder.CreateFPToUI(input_double, param_type);
        return builder.CreateFPToSI(input_double, param_type);
    }
    return nullptr;
}

}  // namespace

void emit_front_eval_wrapper(
    llvm::Module& module,
    llvm::Function& target_function,
    llvm::DominatorTree& dom_tree,
    const std::vector<std::pair<llvm::CmpInst*, std::uint32_t>>& all_cmps,
    const std::vector<BranchAnalysisResult>& fe_results,
    AnalyzeContext& fe_ctx,
    std::uint32_t branch_count,
    bool emit_verify_globals
) {
    std::set<std::uint32_t> evaluable_br_ids;
    for (std::size_t i = 0; i < all_cmps.size(); ++i) {
        if (fe_results[i].is_front_evaluable)
            evaluable_br_ids.insert(all_cmps[i].second);
    }
    if (evaluable_br_ids.empty()) return;

    llvm::Function* pen_function = module.getFunction("__pen");
    if (!pen_function) return;

    std::set<llvm::Instruction*> dag;
    std::set<llvm::AllocaInst*> relevant_allocas;
    for (std::size_t i = 0; i < all_cmps.size(); ++i) {
        if (!fe_results[i].is_front_evaluable) continue;
        auto* cmp = all_cmps[i].first;
        std::set<llvm::Value*> visited;
        collect_dag(cmp->getOperand(0), fe_ctx, visited, dag, relevant_allocas, dom_tree);
        collect_dag(cmp->getOperand(1), fe_ctx, visited, dag, relevant_allocas, dom_tree);
        dag.insert(cmp);
    }

    // Expand DAG with CmpInsts from dominator chains of relevant blocks.
    // These are needed for path condition computation (PHI conversion
    // and store guarding). Without them, path conditions for blocks
    // whose dominator chain involves multiple branches would be incomplete.
    // Only add CmpInsts that are pure (both operands pass check_value_purity)
    // to avoid pulling in loop-carried dependencies.
    // Purity results are cached per-CmpInst: since resolved_phis only
    // grows during analysis, a CmpInst deemed pure stays pure. This
    // reduces the expansion from O(R·B·D) to O(R·B + unique_cmps·D).
    {
        std::set<llvm::BasicBlock*> blocks_in_dag;
        for (llvm::Instruction* inst : dag)
            blocks_in_dag.insert(inst->getParent());

        std::map<llvm::CmpInst*, bool> purity_cache;

        auto is_cmp_pure = [&](llvm::CmpInst* cmp) -> bool {
            auto it = purity_cache.find(cmp);
            if (it != purity_cache.end()) return it->second;
            std::set<llvm::Value*> pv0, pv1;
            Purity p0 = check_value_purity(cmp->getOperand(0), fe_ctx, pv0, 0);
            Purity p1 = check_value_purity(cmp->getOperand(1), fe_ctx, pv1, 0);
            bool result = (p0 == Purity::Pure && p1 == Purity::Pure);
            purity_cache[cmp] = result;
            return result;
        };

        bool expanded = true;
        while (expanded) {
            expanded = false;
            for (llvm::BasicBlock* bb : blocks_in_dag) {
                llvm::BasicBlock* current = bb;
                while (current) {
                    auto* term = llvm::dyn_cast<llvm::BranchInst>(current->getTerminator());
                    if (term && term->isConditional()) {
                        auto* cmp = llvm::dyn_cast<llvm::CmpInst>(term->getCondition());
                        if (cmp && !dag.count(cmp) && is_cmp_pure(cmp)) {
                            dag.insert(cmp);
                            std::set<llvm::Value*> visited2;
                            collect_dag(cmp->getOperand(0), fe_ctx, visited2, dag, relevant_allocas, dom_tree);
                            collect_dag(cmp->getOperand(1), fe_ctx, visited2, dag, relevant_allocas, dom_tree);
                            expanded = true;
                        }
                    }
                    auto* node = dom_tree.getNode(current);
                    if (!node || !node->getIDom()) break;
                    current = node->getIDom()->getBlock();
                }
            }
            if (expanded) {
                for (llvm::Instruction* inst : dag)
                    blocks_in_dag.insert(inst->getParent());
            }
        }
    }

    llvm::LLVMContext& llvm_ctx = module.getContext();
    auto* double_ty = llvm::Type::getDoubleTy(llvm_ctx);
    auto* i32_ty = llvm::Type::getInt32Ty(llvm_ctx);
    auto* i1_ty = llvm::Type::getInt1Ty(llvm_ctx);
    auto* i8_ty = llvm::Type::getInt8Ty(llvm_ctx);

    auto* fe_type = llvm::FunctionType::get(
        llvm::Type::getVoidTy(llvm_ctx),
        {llvm::PointerType::getUnqual(double_ty)},
        false
    );
    llvm::Function* fe_func = module.getFunction("__front_eval");
    if (fe_func) fe_func->eraseFromParent();
    fe_func = llvm::Function::Create(fe_type, llvm::Function::ExternalLinkage, "__front_eval", module);
    fe_func->setCallingConv(llvm::CallingConv::C);

    auto* entry_bb = llvm::BasicBlock::Create(llvm_ctx, "entry", fe_func);
    llvm::IRBuilder<> builder(entry_bb);

    llvm::Argument* params_arg = fe_func->getArg(0);
    params_arg->setName("params");

    std::map<llvm::Value*, llvm::Value*> clone_map;
    std::map<llvm::AllocaInst*, llvm::AllocaInst*> alloca_map;

    const std::vector<bool> unsigned_flags = load_unsigned_parameter_flags(target_function);
    std::size_t param_idx = 0;
    for (llvm::Argument& arg : target_function.args()) {
        auto* gep = builder.CreateConstGEP1_64(double_ty, params_arg, (std::uint64_t)param_idx);
        auto* loaded = builder.CreateLoad(double_ty, gep);
        auto* converted = build_wrapper_param(builder, loaded, arg.getType(), unsigned_flags[param_idx]);
        clone_map[&arg] = converted;
        ++param_idx;
    }

    for (llvm::AllocaInst* orig_alloca : relevant_allocas) {
        auto* wrapper_alloca = builder.CreateAlloca(
            orig_alloca->getAllocatedType(), nullptr, orig_alloca->hasName() ? orig_alloca->getName() + "_fe" : "");
        alloca_map[orig_alloca] = wrapper_alloca;
        auto* undef = llvm::UndefValue::get(orig_alloca->getAllocatedType());
        builder.CreateStore(undef, wrapper_alloca);
    }

    std::set<llvm::BasicBlock*> relevant_blocks;
    for (llvm::Instruction* inst : dag) {
        relevant_blocks.insert(inst->getParent());
    }

    std::map<llvm::BasicBlock*, llvm::Value*> path_cond_map;
    path_cond_map[&target_function.getEntryBlock()] = llvm::ConstantInt::getTrue(llvm_ctx);

    llvm::GlobalVariable* verify_taken = nullptr;
    llvm::GlobalVariable* verify_actual = nullptr;
    if (emit_verify_globals) {
        auto* arr_ty = llvm::ArrayType::get(i8_ty, branch_count);
        verify_taken = new llvm::GlobalVariable(
            module, arr_ty, false, llvm::GlobalVariable::ExternalLinkage,
            llvm::ConstantAggregateZero::get(arr_ty), "__fe_verify_taken");
        verify_actual = new llvm::GlobalVariable(
            module, arr_ty, false, llvm::GlobalVariable::ExternalLinkage,
            llvm::ConstantAggregateZero::get(arr_ty), "__fe_verify_actual");
    }

    // Compute path_cond_map lazily during cloning. We use a function
    // that walks the dominator tree upward and ANDs branch conditions.
    std::function<llvm::Value*(llvm::BasicBlock*)> get_path_cond = [&](llvm::BasicBlock* bb) -> llvm::Value* {
        if (path_cond_map.count(bb)) return path_cond_map[bb];
        // Walk dominator tree upward
        llvm::BasicBlock* idom = dom_tree.getNode(bb)->getIDom()
            ? dom_tree.getNode(bb)->getIDom()->getBlock() : nullptr;
        if (!idom) {
            path_cond_map[bb] = llvm::ConstantInt::getTrue(llvm_ctx);
            return path_cond_map[bb];
        }
        llvm::Value* parent_cond = get_path_cond(idom);
        auto* term = llvm::dyn_cast<llvm::BranchInst>(idom->getTerminator());
        if (term && term->isConditional()) {
            auto* sel_cmp = llvm::dyn_cast<llvm::CmpInst>(term->getCondition());
            if (sel_cmp && clone_map.count(sel_cmp)) {
                auto* cloned_sel = llvm::cast<llvm::Value>(clone_map[sel_cmp]);
                llvm::BasicBlock* true_succ = term->getSuccessor(0);
                if (dom_tree.dominates(true_succ, bb)) {
                    path_cond_map[bb] = builder.CreateAnd(parent_cond, cloned_sel);
                } else {
                    path_cond_map[bb] = builder.CreateAnd(parent_cond, builder.CreateNot(cloned_sel));
                }
                return path_cond_map[bb];
            }
        }
        path_cond_map[bb] = parent_cond;
        return path_cond_map[bb];
    };

    auto try_clone_instruction = [&](
        llvm::Instruction& inst
    ) -> bool {
        if (clone_map.count(&inst)) return true;
        if (!dag.count(&inst)) return true;

        if (auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(&inst)) return true;

        if (auto* store = llvm::dyn_cast<llvm::StoreInst>(&inst)) {
            llvm::Value* store_ptr = store->getPointerOperand();
            llvm::Value* base = strip_pointer(store_ptr);
            auto* orig_alloca = llvm::dyn_cast<llvm::AllocaInst>(base);
            if (!orig_alloca || !alloca_map.count(orig_alloca)) return true;

            auto* val_op = store->getValueOperand();
            if (!clone_map.count(val_op)) {
                if (auto* vi = llvm::dyn_cast<llvm::Instruction>(val_op))
                    if (dag.count(vi)) return false;
            }

            std::vector<llvm::Value*> indices;
            llvm::Type* gep_source_ty = nullptr;
            llvm::Value* ptr = store_ptr;
            while (ptr != base) {
                if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
                    if (!gep_source_ty) gep_source_ty = gep_op->getSourceElementType();
                    for (unsigned i = 1; i < gep_op->getNumOperands(); ++i) {
                        auto* orig_idx = gep_op->getOperand(i);
                        if (!clone_map.count(orig_idx)) {
                            if (auto* ii = llvm::dyn_cast<llvm::Instruction>(orig_idx))
                                if (dag.count(ii)) return false;
                        }
                        indices.push_back(clone_map.count(orig_idx) ? clone_map[orig_idx] : orig_idx);
                    }
                    ptr = gep_op->getPointerOperand();
                } else break;
            }

            auto* wrapper_alloca = alloca_map[orig_alloca];
            llvm::Value* cloned_ptr = wrapper_alloca;
            if (!indices.empty()) {
                if (!gep_source_ty) gep_source_ty = orig_alloca->getAllocatedType();
                cloned_ptr = builder.CreateGEP(gep_source_ty, wrapper_alloca, indices);
            }

            llvm::Value* cloned_val = clone_map.count(val_op) ? clone_map[val_op] : val_op;
            llvm::Type* store_ty = val_op->getType();
            auto* old_val = builder.CreateLoad(store_ty, cloned_ptr);
            auto* path_cond = get_path_cond(store->getParent());
            auto* new_val = builder.CreateSelect(path_cond, cloned_val, old_val);
            builder.CreateStore(new_val, cloned_ptr);
            return true;
        }

        if (auto* load = llvm::dyn_cast<llvm::LoadInst>(&inst)) {
            if (load->isVolatile()) return true;
            llvm::Value* load_ptr = load->getPointerOperand();
            llvm::Value* base = strip_pointer(load_ptr);
            auto* orig_alloca = llvm::dyn_cast<llvm::AllocaInst>(base);
            if (orig_alloca && alloca_map.count(orig_alloca)) {
                std::vector<llvm::Value*> indices;
                llvm::Type* gep_source_ty = nullptr;
                llvm::Value* ptr = load_ptr;
                while (ptr != base) {
                    if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
                        if (!gep_source_ty) gep_source_ty = gep_op->getSourceElementType();
                        for (unsigned i = 1; i < gep_op->getNumOperands(); ++i) {
                            auto* orig_idx = gep_op->getOperand(i);
                            if (!clone_map.count(orig_idx)) {
                                if (auto* ii = llvm::dyn_cast<llvm::Instruction>(orig_idx))
                                    if (dag.count(ii)) return false;
                            }
                            indices.push_back(clone_map.count(orig_idx) ? clone_map[orig_idx] : orig_idx);
                        }
                        ptr = gep_op->getPointerOperand();
                    } else break;
                }
                auto* wrapper_alloca = alloca_map[orig_alloca];
                llvm::Value* cloned_ptr = wrapper_alloca;
                if (!indices.empty()) {
                    if (!gep_source_ty) gep_source_ty = orig_alloca->getAllocatedType();
                    cloned_ptr = builder.CreateGEP(gep_source_ty, wrapper_alloca, indices);
                }
                clone_map[load] = builder.CreateLoad(load->getType(), cloned_ptr);
                return true;
            }
            // Const-global load: clone the GEP + load directly.
            auto* gv = llvm::dyn_cast<llvm::GlobalVariable>(base);
            if (gv && gv->isConstant()) {
                llvm::Value* cloned_ptr = base;
                if (load_ptr != base) {
                    std::vector<llvm::Value*> indices;
                    llvm::Value* ptr = load_ptr;
                    while (ptr != base) {
                        if (auto* gep_op = llvm::dyn_cast<llvm::GEPOperator>(ptr)) {
                            for (unsigned i = 1; i < gep_op->getNumOperands(); ++i) {
                                auto* orig_idx = gep_op->getOperand(i);
                                if (!clone_map.count(orig_idx)) {
                                    if (auto* ii = llvm::dyn_cast<llvm::Instruction>(orig_idx))
                                        if (dag.count(ii)) return false;
                                }
                                indices.push_back(clone_map.count(orig_idx) ? clone_map[orig_idx] : orig_idx);
                            }
                            ptr = gep_op->getPointerOperand();
                        } else break;
                    }
                    if (!indices.empty()) {
                        cloned_ptr = builder.CreateGEP(
                            gv->getValueType(), base, indices);
                    }
                }
                clone_map[load] = builder.CreateLoad(load->getType(), cloned_ptr);
                return true;
            }
            return true;
        }

        if (auto* phi = llvm::dyn_cast<llvm::PHINode>(&inst)) {
            if (!fe_ctx.resolved_phis.count(phi) || phi->getNumIncomingValues() != 2) return true;

            // Try find_phi_selector first (handles simple if-else PHIs
            // where a single branch at the common dominator controls
            // which incoming block is reached).
            auto* selector = find_phi_selector(phi, dom_tree);
            if (selector && clone_map.count(selector) &&
                clone_map.count(phi->getIncomingValue(0)) &&
                clone_map.count(phi->getIncomingValue(1))) {
                auto* cloned_sel = llvm::cast<llvm::Value>(clone_map[selector]);
                bool inc0_true = phi_incoming_is_true_side(phi, dom_tree);
                llvm::Value* c0 = clone_map[phi->getIncomingValue(0)];
                llvm::Value* c1 = clone_map[phi->getIncomingValue(1)];
                clone_map[phi] = inc0_true
                    ? builder.CreateSelect(cloned_sel, c0, c1)
                    : builder.CreateSelect(cloned_sel, c1, c0);
                return true;
            }

            // Fallback: use path condition of incoming block 0 as select.
            // path_cond[B0] is true when virtual execution reached B0,
            // false when it didn't (meaning it came from B1).
            // This requires all CmpInsts on the dominator chain to be
            // cloned first — the worklist will retry if not ready.
            auto* bb0 = phi->getIncomingBlock(0);
            if (!path_cond_map.count(bb0)) {
                // Try to compute path condition — may fail if CmpInsts
                // on the dominator chain aren't cloned yet.
                // Check if all needed CmpInsts are ready.
                bool ready = true;
                llvm::BasicBlock* cur = bb0;
                while (cur) {
                    auto* term = llvm::dyn_cast<llvm::BranchInst>(cur->getTerminator());
                    if (term && term->isConditional()) {
                        auto* cmp = llvm::dyn_cast<llvm::CmpInst>(term->getCondition());
                        if (cmp && dag.count(cmp) && !clone_map.count(cmp)) {
                            ready = false;
                            break;
                        }
                    }
                    auto* node = dom_tree.getNode(cur);
                    if (!node || !node->getIDom()) break;
                    cur = node->getIDom()->getBlock();
                }
                if (!ready) return false;
                get_path_cond(bb0);
            }
            if (!path_cond_map.count(bb0)) return false;
            if (!clone_map.count(phi->getIncomingValue(0)) || !clone_map.count(phi->getIncomingValue(1))) return false;
            llvm::Value* sel_cond = path_cond_map[bb0];
            llvm::Value* c0 = clone_map[phi->getIncomingValue(0)];
            llvm::Value* c1 = clone_map[phi->getIncomingValue(1)];
            clone_map[phi] = builder.CreateSelect(sel_cond, c0, c1);
            return true;
        }

        if (auto* call = llvm::dyn_cast<llvm::CallInst>(&inst)) {
            llvm::Function* callee = call->getCalledFunction();
            if (!callee) return true;
            std::vector<llvm::Value*> args;
            for (unsigned i = 0; i < call->getNumOperands() - 1; ++i) {
                auto* a = call->getArgOperand(i);
                if (!clone_map.count(a)) {
                    if (auto* ai = llvm::dyn_cast<llvm::Instruction>(a))
                        if (dag.count(ai)) return false;
                }
                args.push_back(clone_map.count(a) ? clone_map[a] : a);
            }
            clone_map[call] = builder.CreateCall(callee, args);
            return true;
        }

        if (auto* cmp = llvm::dyn_cast<llvm::CmpInst>(&inst)) {
            auto* lhs = cmp->getOperand(0);
            auto* rhs = cmp->getOperand(1);
            if (!clone_map.count(lhs)) {
                if (auto* li = llvm::dyn_cast<llvm::Instruction>(lhs))
                    if (dag.count(li)) return false;
            }
            if (!clone_map.count(rhs)) {
                if (auto* ri = llvm::dyn_cast<llvm::Instruction>(rhs))
                    if (dag.count(ri)) return false;
            }
            auto* cl = clone_map.count(lhs) ? clone_map[lhs] : lhs;
            auto* cr = clone_map.count(rhs) ? clone_map[rhs] : rhs;
            auto* cloned_cmp = builder.CreateCmp(cmp->getPredicate(), cl, cr);
            clone_map[cmp] = cloned_cmp;

            auto br_id_it = std::find_if(all_cmps.begin(), all_cmps.end(),
                [cmp](const auto& p) { return p.first == cmp; });
            if (br_id_it != all_cmps.end() && evaluable_br_ids.count(br_id_it->second)) {
                std::uint32_t br_id = br_id_it->second;
                std::uint32_t cmp_id = static_cast<std::uint32_t>(cmp->getPredicate());
                bool is_int = llvm::isa<llvm::ICmpInst>(cmp);
                auto* lhs_d = convert_operand_to_double(builder, cl, cmp_id);
                auto* rhs_d = convert_operand_to_double(builder, cr, cmp_id);
                if (lhs_d && rhs_d) {
                    builder.CreateCall(pen_function, {
                        lhs_d, rhs_d,
                        llvm::ConstantInt::get(i32_ty, br_id, false),
                        llvm::ConstantInt::get(i32_ty, cmp_id, false),
                        llvm::ConstantInt::get(i1_ty, is_int),
                        cloned_cmp
                    });
                    if (emit_verify_globals && verify_taken) {
                        auto* gep = builder.CreateConstGEP1_32(i8_ty, verify_taken, br_id);
                        auto* ext = builder.CreateZExt(cloned_cmp, i8_ty);
                        auto* plus1 = builder.CreateAdd(ext, llvm::ConstantInt::get(i8_ty, 1));
                        builder.CreateStore(plus1, gep);
                    }
                }
            }
            return true;
        }

        if (auto* ip = llvm::dyn_cast<llvm::Instruction>(&inst)) {
            if (!is_pure_instruction_type(ip)) return true;
            std::vector<llvm::Value*> ops;
            for (unsigned i = 0; i < ip->getNumOperands(); ++i) {
                auto* o = ip->getOperand(i);
                if (!clone_map.count(o)) {
                    if (auto* oi = llvm::dyn_cast<llvm::Instruction>(o))
                        if (dag.count(oi)) return false;
                }
                ops.push_back(clone_map.count(o) ? clone_map[o] : o);
            }
            auto* cloned = builder.Insert(ip->clone());
            for (unsigned i = 0; i < ops.size(); ++i)
                cloned->setOperand(i, ops[i]);
            if (!cloned->getType()->isVoidTy())
                clone_map[ip] = cloned;
            else
                cloned->eraseFromParent();
            return true;
        }
        return true;
    };

    bool changed = true;
    while (changed) {
        changed = false;
        for (llvm::BasicBlock& bb : target_function) {
            if (!relevant_blocks.count(&bb)) continue;
            for (llvm::Instruction& inst : bb) {
                if (!dag.count(&inst)) continue;
                if (clone_map.count(&inst)) continue;
                if (try_clone_instruction(inst)) {
                    if (clone_map.count(&inst)) changed = true;
                }
            }
        }
    }

    builder.CreateRetVoid();
}

}  // namespace front_eval
