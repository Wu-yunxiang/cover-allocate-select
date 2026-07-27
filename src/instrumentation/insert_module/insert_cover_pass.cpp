#include "instrumentation/insert_module/cmp_encoding.h"
#include "instrumentation/insert_module/front_eval.h"
#include "instrumentation/insert_module/front_eval_emit.h"
#include "utils/output_paths.h"

#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace llvm;

namespace {

cl::opt<std::string> funcname(
    "funcname",
    cl::desc("Specify the target function name"),
    cl::value_desc("funcname")
);

constexpr std::int32_t k_root_parent = -1;

void validate_target_signature(const Function& function) {
    if (function.isVarArg()) {
        report_fatal_error("variadic target functions are not supported");
    }

    for (const Argument& argument : function.args()) {
        const Type* type = argument.getType();
        if (type->isPointerTy() || type->isArrayTy() || type->isStructTy() ||
            type->isVectorTy() || type->isFunctionTy()) {
            report_fatal_error("pointer, array, aggregate, vector, and function parameters are not supported");
        }
        if (!type->isIntegerTy() && !type->isFloatTy() && !type->isDoubleTy()) {
            report_fatal_error("only scalar integer, float, and double parameters are supported");
        }
    }
}

bool is_supported_cmp_operand_type(const Type* type) {
    return type->isIntegerTy() || type->isFloatTy() || type->isDoubleTy();
}

Value* convert_cmp_operand_to_double(
    IRBuilder<>& builder,
    Value* operand,
    std::uint32_t cmp_id
) {
    Type* operand_type = operand->getType();
    if (operand_type->isDoubleTy()) {
        return operand;
    }
    if (operand_type->isFloatTy()) {
        return builder.CreateFPExt(operand, builder.getDoubleTy());
    }
    if (operand_type->isIntegerTy()) {
        if (cmp_encoding::is_unsigned_icmp(cmp_id)) {
            return builder.CreateUIToFP(operand, builder.getDoubleTy());
        }
        return builder.CreateSIToFP(operand, builder.getDoubleTy());
    }

    report_fatal_error("unsupported comparison operand type");
}

Value* build_wrapper_argument_value(
    IRBuilder<>& builder,
    Value* input_value,
    Type* parameter_type,
    bool treat_as_unsigned
) {
    if (parameter_type->isDoubleTy()) {
        return input_value;
    }
    if (parameter_type->isFloatTy()) {
        return builder.CreateFPTrunc(input_value, parameter_type);
    }
    if (parameter_type->isIntegerTy(1)) {
        return builder.CreateFCmpONE(
            input_value,
            ConstantFP::get(builder.getDoubleTy(), 0.0)
        );
    }
    if (parameter_type->isIntegerTy()) {
        if (treat_as_unsigned) {
            return builder.CreateFPToUI(input_value, parameter_type);
        }
        return builder.CreateFPToSI(input_value, parameter_type);
    }

    report_fatal_error("unsupported wrapper parameter type");
}

void create_parent_directory_for_output(StringRef output_path) {
    SmallString<256> parent_path(output_path);
    sys::path::remove_filename(parent_path);
    if (!parent_path.empty()) {
        std::error_code error = sys::fs::create_directories(parent_path);
        if (error) {
            report_fatal_error("failed to create metadata output directory");
        }
    }
}

void write_metadata_file(
    const Function& function,
    std::int32_t branch_count,
    const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges
) {
    create_parent_directory_for_output(k_instrumentation_result_path);

    std::ofstream output(k_instrumentation_result_path);
    if (!output.is_open()) {
        report_fatal_error("failed to open metadata output file");
    }

    output << function.arg_size() << ' ' << branch_count * 2 << '\n';
    for (const auto& [parent, child] : edges) {
        output << parent << ' ' << child << '\n';
    }
}

Function* get_or_create_pen_function(Module& module) {
    Function* pen_function = module.getFunction("__pen");
    if (pen_function != nullptr) {
        return pen_function;
    }

    std::vector<Type*> parameter_types {
        Type::getDoubleTy(module.getContext()),
        Type::getDoubleTy(module.getContext()),
        Type::getInt32Ty(module.getContext()),
        Type::getInt32Ty(module.getContext()),
        Type::getInt1Ty(module.getContext()),
        Type::getInt1Ty(module.getContext())
    };
    FunctionType* function_type = FunctionType::get(
        Type::getVoidTy(module.getContext()),
        parameter_types,
        false
    );
    pen_function = Function::Create(
        function_type,
        Function::ExternalLinkage,
        "__pen",
        module
    );
    pen_function->setCallingConv(CallingConv::C);
    return pen_function;
}

void create_uniform_entry_wrapper(Module& module, Function& target_function) {
    Function* wrapper = module.getFunction("__function_under_cover_entry");
    const std::vector<bool> unsigned_parameter_flags = front_eval::load_unsigned_parameter_flags(target_function);
    FunctionType* wrapper_type = FunctionType::get(
        Type::getVoidTy(module.getContext()),
        {PointerType::getUnqual(Type::getDoubleTy(module.getContext()))},
        false
    );
    if (wrapper != nullptr) {
        if (wrapper->getFunctionType() != wrapper_type) {
            report_fatal_error("__function_under_cover_entry has an incompatible signature");
        }
        if (!wrapper->isDeclaration()) {
            wrapper->deleteBody();
        }
    } else {
        wrapper = Function::Create(
            wrapper_type,
            Function::ExternalLinkage,
            "__function_under_cover_entry",
            module
        );
        wrapper->setCallingConv(CallingConv::C);
    }

    BasicBlock* entry_block = BasicBlock::Create(module.getContext(), "entry", wrapper);
    IRBuilder<> builder(entry_block);

    Argument* input_values = wrapper->getArg(0);
    input_values->setName("input_values");

    Function* front_eval_func = module.getFunction("__front_eval");
    if (front_eval_func) {
        builder.CreateCall(front_eval_func, {input_values});
    }

    std::vector<Value*> call_arguments;
    call_arguments.reserve(target_function.arg_size());
    std::size_t parameter_index = 0;
    for (Argument& argument : target_function.args()) {
        Value* input_pointer = builder.CreateConstGEP1_64(
            builder.getDoubleTy(),
            input_values,
            static_cast<std::uint64_t>(parameter_index)
        );
        Value* input_value = builder.CreateLoad(builder.getDoubleTy(), input_pointer);
        call_arguments.push_back(build_wrapper_argument_value(
            builder,
            input_value,
            argument.getType(),
            unsigned_parameter_flags[parameter_index]
        ));
        ++parameter_index;
    }

    builder.CreateCall(&target_function, call_arguments);
    builder.CreateRetVoid();
}

// Forward DFS: returns true if `start` can reach `target` in the CFG.
// If start == target, returns true (a block trivially reaches itself).
// Check whether ALL CFG paths from `start` reach `target`.
// Returns false if any path hits a ReturnInst or dead end before target.
// Equivalent to: target post-dominates start.
// O(B+E) per call, same complexity as the old can_reach.
bool all_paths_reach(BasicBlock* start, BasicBlock* target) {
    if (start == target) return true;
    std::set<BasicBlock*> visited;
    std::vector<BasicBlock*> work_stack;
    work_stack.push_back(start);
    while (!work_stack.empty()) {
        BasicBlock* current = work_stack.back();
        work_stack.pop_back();
        if (current == target) continue;
        if (visited.count(current)) continue;
        visited.insert(current);

        Instruction* terminator = current->getTerminator();
        if (isa<ReturnInst>(terminator)) return false;
        if (terminator->getNumSuccessors() == 0) return false;

        if (auto* branch = dyn_cast<BranchInst>(terminator)) {
            for (unsigned i = 0; i < branch->getNumSuccessors(); ++i)
                work_stack.push_back(branch->getSuccessor(i));
        } else if (auto* sw = dyn_cast<SwitchInst>(terminator)) {
            for (unsigned i = 0; i < sw->getNumSuccessors(); ++i)
                work_stack.push_back(sw->getSuccessor(i));
        } else if (auto* ibr = dyn_cast<IndirectBrInst>(terminator)) {
            for (unsigned i = 0; i < ibr->getNumDestinations(); ++i)
                work_stack.push_back(ibr->getDestination(i));
        }
    }
    return true;
}

// Find the shortest path (fewest condition branches) from `start` to `target`.
// Returns a list of (branch_id, is_true_exit) pairs for the condition branches
// along the path, in execution order. Uses BFS with parent-pointer
// path reconstruction. O(B+E) per call.
struct PathStep {
    std::uint32_t branch_id;
    bool is_true_exit;
};

std::optional<std::vector<PathStep>> find_shortest_condition_path(
    BasicBlock* start,
    BasicBlock* target,
    const std::map<Instruction*, std::uint32_t>& condition_id_by_instruction
) {
    if (start == target) return std::vector<PathStep>{};

    // BFS with condition-count as distance
    struct BFSNode {
        BasicBlock* block;
        BasicBlock* predecessor;
        std::uint32_t branch_id;   // branch taken from predecessor to here
        bool is_true_exit;
    };

    std::queue<BFSNode> queue;
    std::map<BasicBlock*, BFSNode> visited;

    auto get_successors = [](BasicBlock* bb) -> std::vector<BasicBlock*> {
        std::vector<BasicBlock*> succs;
        Instruction* term = bb->getTerminator();
        if (auto* br = dyn_cast<BranchInst>(term))
            for (unsigned i = 0; i < br->getNumSuccessors(); ++i)
                succs.push_back(br->getSuccessor(i));
        else if (auto* sw = dyn_cast<SwitchInst>(term))
            for (unsigned i = 0; i < sw->getNumSuccessors(); ++i)
                succs.push_back(sw->getSuccessor(i));
        else if (auto* ibr = dyn_cast<IndirectBrInst>(term))
            for (unsigned i = 0; i < ibr->getNumDestinations(); ++i)
                succs.push_back(ibr->getDestination(i));
        return succs;
    };

    auto get_branch_info = [&](BasicBlock* pred, BasicBlock* succ)
        -> std::pair<std::uint32_t, bool> {
        Instruction* term = pred->getTerminator();
        if (auto* br = dyn_cast<BranchInst>(term)) {
            auto it = condition_id_by_instruction.find(br);
            if (it != condition_id_by_instruction.end()) {
                bool is_true = (br->getSuccessor(0) == succ);
                return {it->second, is_true};
            }
        }
        return {0, false};  // not a tracked condition
    };

    queue.push({start, nullptr, 0, false});
    visited[start] = {start, nullptr, 0, false};

    while (!queue.empty()) {
        BFSNode cur = queue.front();
        queue.pop();

        if (cur.block == target) {
            // Reconstruct path from target back to start
            std::vector<PathStep> path;
            BasicBlock* b = target;
            while (b != start) {
                auto it = visited.find(b);
                if (it == visited.end() || it->second.predecessor == nullptr) break;
                // Only include blocks where a tracked condition was taken
                auto [br_id, is_true] = get_branch_info(it->second.predecessor, b);
                if (it->second.predecessor != start || br_id != 0 || is_true) {
                    // Check if predecessor has a tracked condition
                    Instruction* pred_term = it->second.predecessor->getTerminator();
                    auto cond_it = condition_id_by_instruction.find(pred_term);
                    if (cond_it != condition_id_by_instruction.end()) {
                        path.push_back({cond_it->second, is_true});
                    }
                }
                b = it->second.predecessor;
            }
            std::reverse(path.begin(), path.end());
            return path;
        }

        for (BasicBlock* succ : get_successors(cur.block)) {
            if (visited.count(succ)) continue;
            auto [br_id, is_true] = get_branch_info(cur.block, succ);
            visited[succ] = {succ, cur.block, br_id, is_true};
            queue.push({succ, cur.block, br_id, is_true});
        }
    }
    return std::nullopt;
}

struct InsertCoverPass : public PassInfoMixin<InsertCoverPass> {
    bool instrument(Module& module) {
        if (funcname.empty()) {
            report_fatal_error("funcname must be provided");
        }

        Function* target_function = module.getFunction(funcname);
        if (target_function == nullptr) {
            report_fatal_error("target function not found");
        }
        if (target_function->isDeclaration()) {
            report_fatal_error("target function must have a definition");
        }

        validate_target_signature(*target_function);

        std::map<Instruction*, std::uint32_t> condition_id_by_instruction;
        std::vector<Instruction*> condition_instructions;
        std::map<Instruction*, BasicBlock*> block_by_instruction;
        std::uint32_t branch_count = 0;

        for (BasicBlock& block : *target_function) {
            for (Instruction& instruction : block) {
                if (auto* branch = dyn_cast<BranchInst>(&instruction)) {
                    if (!branch->isConditional()) {
                        continue;
                    }
                    if (!isa<CmpInst>(branch->getCondition())) {
                        continue;
                    }
                } else if (auto* select = dyn_cast<SelectInst>(&instruction)) {
                    if (!isa<CmpInst>(select->getCondition())) {
                        continue;
                    }
                } else {
                    continue;
                }

                condition_id_by_instruction[&instruction] = branch_count++;
                condition_instructions.push_back(&instruction);
                block_by_instruction[&instruction] = &block;
            }
        }

        std::unordered_map<BasicBlock*, std::uint32_t> block_index_by_pointer;
        std::vector<BasicBlock*> blocks;
        blocks.reserve(target_function->size());
        for (BasicBlock& block : *target_function) {
            block_index_by_pointer[&block] = static_cast<std::uint32_t>(blocks.size());
            blocks.push_back(&block);
        }

        DominatorTree dominator_tree;
        dominator_tree.recalculate(*target_function);

        std::vector<std::int32_t> parent_exit_by_block(blocks.size(), k_root_parent);

        // chain_map: for blocks that need path chaining, maps block →
        // the parent_exit that should override the default DFS assignment.
        // Built dynamically during DFS when all_paths_reach detects that
        // neither successor dominates the block but the branch still
        // affects reachability (partial early-return paths).
        std::map<BasicBlock*, std::int32_t> chain_map;

        std::function<void(DomTreeNode*, std::int32_t)> dfs_assign_parent =
            [&](DomTreeNode* node, std::int32_t current_parent_exit) {
                BasicBlock* block = node->getBlock();
                std::int32_t block_parent_exit = current_parent_exit;

                // Check if chain_map already has an override for this block
                auto chain_it = chain_map.find(block);
                if (chain_it != chain_map.end()) {
                    block_parent_exit = chain_it->second;
                } else if (node->getIDom() != nullptr) {
                    BasicBlock* idom_block = node->getIDom()->getBlock();
                    Instruction* terminator = idom_block->getTerminator();
                    if (auto* branch = dyn_cast<BranchInst>(terminator)) {
                        auto condition_it = condition_id_by_instruction.find(branch);
                        if (branch->isConditional() &&
                            condition_it != condition_id_by_instruction.end()) {
                            BasicBlock* true_successor = branch->getSuccessor(0);
                            BasicBlock* false_successor = branch->getSuccessor(1);
                            const bool governed_by_true =
                                dominator_tree.dominates(true_successor, block);
                            const bool governed_by_false =
                                dominator_tree.dominates(false_successor, block);
                            const std::int32_t branch_id =
                                static_cast<std::int32_t>(condition_it->second);

                            if (governed_by_true && !governed_by_false) {
                                block_parent_exit = branch_id;
                            } else if (!governed_by_true && governed_by_false) {
                                block_parent_exit = branch_id + static_cast<std::int32_t>(branch_count);
                            } else if (!governed_by_true && !governed_by_false) {
                                // Neither successor dominates the block.
                                // Use all_paths_reach to determine whether
                                // the branch affects reachability.
                                const bool true_all =
                                    all_paths_reach(true_successor, block);
                                const bool false_all =
                                    all_paths_reach(false_successor, block);

                                if (true_all && false_all) {
                                    // Standard merge: branch does not
                                    // affect reachability. Keep parent.
                                } else if (true_all && !false_all) {
                                    // False side has early return.
                                    block_parent_exit = branch_id;
                                } else if (!true_all && false_all) {
                                    // True side has early return.
                                    block_parent_exit =
                                        branch_id + static_cast<std::int32_t>(branch_count);
                                } else {
                                    // Both sides have early return but
                                    // block is still reachable. Find the
                                    // shortest condition path from each
                                    // side and chain the intermediate
                                    // branches into the tree.
                                    auto true_path = find_shortest_condition_path(
                                        true_successor, block,
                                        condition_id_by_instruction);
                                    auto false_path = find_shortest_condition_path(
                                        false_successor, block,
                                        condition_id_by_instruction);

                                    // Choose the path with fewer conditions
                                    bool use_true = true_path.has_value();
                                    if (true_path.has_value() && false_path.has_value()) {
                                        use_true =
                                            true_path->size() <= false_path->size();
                                    } else if (!true_path.has_value() && false_path.has_value()) {
                                        use_true = false;
                                    }

                                    const auto& chosen_path = use_true ? true_path : false_path;
                                    BasicBlock* chosen_start = use_true ? true_successor : false_successor;

                                    if (chosen_path.has_value() && !chosen_path->empty()) {
                                        // Chain: branch → B1 → B2 → ... → Bk → block
                                        // block's parent = Bk's exit
                                        // Bk's parent = B(k-1)'s exit
                                        // ...
                                        // B1's parent = branch's exit
                                        const auto& steps = *chosen_path;

                                        // Walk the chosen path in CFG to get
                                        // the block of each intermediate branch
                                        BasicBlock* cur_block = chosen_start;
                                        std::int32_t prev_exit =
                                            use_true ? branch_id
                                                     : branch_id + static_cast<std::int32_t>(branch_count);

                                        for (std::size_t i = 0; i < steps.size(); ++i) {
                                            const auto& step = steps[i];
                                            // The branch instruction for this step
                                            // is in cur_block's terminator (if it's
                                            // a conditional branch with a tracked ID)
                                            // Actually, steps are branches ALONG the
                                            // path, not at the start. We need to find
                                            // each branch's block.

                                            // Find the branch instruction with this branch_id
                                            Instruction* branch_inst = nullptr;
                                            for (auto& [inst, id] : condition_id_by_instruction) {
                                                if (id == step.branch_id) {
                                                    branch_inst = inst;
                                                    break;
                                                }
                                            }
                                            if (!branch_inst) break;

                                            BasicBlock* branch_block =
                                                branch_inst->getParent();
                                            std::int32_t step_exit =
                                                step.is_true_exit
                                                    ? static_cast<std::int32_t>(step.branch_id)
                                                    : static_cast<std::int32_t>(step.branch_id) +
                                                          static_cast<std::int32_t>(branch_count);

                                            // Set this branch's block parent to prev_exit
                                            chain_map[branch_block] = prev_exit;

                                            // The next segment's parent is this step's exit
                                            prev_exit = step_exit;

                                            // Move cur_block to the successor
                                            if (auto* br = dyn_cast<BranchInst>(branch_inst)) {
                                                cur_block = step.is_true_exit
                                                    ? br->getSuccessor(0)
                                                    : br->getSuccessor(1);
                                            }
                                        }

                                        // block's parent is the last step's exit
                                        block_parent_exit = prev_exit;
                                    } else {
                                        // Empty path or no path — direct assignment
                                        block_parent_exit =
                                            use_true ? branch_id
                                                     : branch_id + static_cast<std::int32_t>(branch_count);
                                    }
                                }
                            }
                        }
                    }
                }

                parent_exit_by_block[block_index_by_pointer[block]] = block_parent_exit;
                for (DomTreeNode* child : *node) {
                    dfs_assign_parent(child, block_parent_exit);
                }
            };

        if (DomTreeNode* root_node = dominator_tree.getRootNode()) {
            dfs_assign_parent(root_node, k_root_parent);
        }

        // ── Front-eval purity analysis ──
        std::vector<std::pair<llvm::CmpInst*, std::uint32_t>> front_eval_cmps;
        for (Instruction* instruction : condition_instructions) {
            auto* cmp = cast<CmpInst>(
                isa<BranchInst>(instruction)
                    ? cast<BranchInst>(instruction)->getCondition()
                    : cast<SelectInst>(instruction)->getCondition()
            );
            front_eval_cmps.emplace_back(cmp, condition_id_by_instruction[instruction]);
        }

        front_eval::AnalyzeContext fe_ctx {
            *target_function,
            {},
            {},
            {},
            {},
            {},
            {},
            256
        };

        auto fe_results_pass1 = front_eval::analyze_all_branches(front_eval_cmps, fe_ctx);
        front_eval::resolve_phis(fe_ctx);
        auto fe_results = front_eval::analyze_all_branches(front_eval_cmps, fe_ctx);

        {
            create_parent_directory_for_output(k_instrumentation_result_path);
            std::string output_dir = k_instrumentation_result_path;
            size_t slash = output_dir.find_last_of('/');
            if (slash != std::string::npos) output_dir = output_dir.substr(0, slash);

            // Assign layer: 0=not evaluable, 1=Layer-1 (pass1 evaluable),
            // 2=Layer-2 (pass1 not evaluable but pass2 evaluable).
            for (std::size_t i = 0; i < fe_results.size(); ++i) {
                if (!fe_results[i].is_front_evaluable) {
                    fe_results[i].layer = 0;
                } else if (fe_results_pass1[i].is_front_evaluable) {
                    fe_results[i].layer = 1;
                } else {
                    fe_results[i].layer = 2;
                }
            }

            std::uint32_t evaluable_count = 0;
            std::uint32_t layer1_count = 0;
            for (const auto& r : fe_results) {
                if (r.is_front_evaluable) ++evaluable_count;
                if (r.layer == 1) ++layer1_count;
            }

            // File 1: front_eval_p_ratio.txt — P(f) summary
            {
                std::ofstream out(output_dir + "/front_eval_p_ratio.txt");
                if (out.is_open()) {
                    out << "P(f) = " << evaluable_count << "/" << branch_count
                        << " = " << (100.0 * evaluable_count / branch_count) << "%\n";
                    out << "Layer-1: " << layer1_count << "/" << branch_count << "\n";
                    out << "Layer-2 gain: " << (evaluable_count - layer1_count) << " branches\n";
                }
            }

            // File 2: front_eval_status.txt — per-branch front-eval status
            {
                std::ofstream out(output_dir + "/front_eval_status.txt");
                if (out.is_open()) {
                    out << "branch_id  layer  own_deps(hex)\n";
                    for (std::size_t i = 0; i < front_eval_cmps.size(); ++i) {
                        out << front_eval_cmps[i].second << "  "
                            << fe_results[i].layer << "  "
                            << "0x" << std::hex << fe_results[i].own_numerical_deps << std::dec
                            << "\n";
                    }
                }
            }

            // File 3: front_eval_deps.txt — per-branch input dependency masks
            {
                auto compute_backward_reachable = [](BasicBlock* start) {
                    std::set<BasicBlock*> reachable;
                    std::vector<BasicBlock*> work;
                    for (BasicBlock* pred : predecessors(start))
                        work.push_back(pred);
                    while (!work.empty()) {
                        BasicBlock* cur = work.back();
                        work.pop_back();
                        if (reachable.count(cur)) continue;
                        reachable.insert(cur);
                        for (BasicBlock* pred : predecessors(cur))
                            work.push_back(pred);
                    }
                    return reachable;
                };

                std::map<BasicBlock*, std::uint64_t> block_own_deps;
                for (std::size_t i = 0; i < front_eval_cmps.size(); ++i) {
                    BasicBlock* bb = front_eval_cmps[i].first->getParent();
                    block_own_deps[bb] |= fe_results[i].own_numerical_deps;
                }

                std::ofstream out(output_dir + "/front_eval_deps.txt");
                if (out.is_open()) {
                    out << "branch_id  own_deps  reach_deps  control_deps\n";
                    for (std::size_t i = 0; i < front_eval_cmps.size(); ++i) {
                        auto* cmp = front_eval_cmps[i].first;
                        std::uint32_t br_id = front_eval_cmps[i].second;
                        BasicBlock* bb = cmp->getParent();

                        auto backward = compute_backward_reachable(bb);
                        std::uint64_t reach_deps = fe_results[i].own_numerical_deps;
                        for (BasicBlock* rb : backward) {
                            auto it = block_own_deps.find(rb);
                            if (it != block_own_deps.end())
                                reach_deps |= it->second;
                        }
                        std::uint64_t control_deps = reach_deps & ~fe_results[i].own_numerical_deps;

                        out << br_id << "  0x" << std::hex
                            << fe_results[i].own_numerical_deps << "  0x"
                            << reach_deps << "  0x" << control_deps
                            << std::dec << "\n";
                    }
                }
            }
        }

        std::vector<std::pair<std::uint32_t, std::uint32_t>> tree_edges;
        tree_edges.reserve(condition_instructions.size() * 2);
        for (Instruction* instruction : condition_instructions) {
            const std::uint32_t branch_id = condition_id_by_instruction[instruction];
            const BasicBlock* block = block_by_instruction[instruction];
            const std::int32_t parent_exit =
                parent_exit_by_block[block_index_by_pointer[const_cast<BasicBlock*>(block)]];

            if (parent_exit != k_root_parent) {
                tree_edges.emplace_back(
                    static_cast<std::uint32_t>(parent_exit),
                    branch_id
                );
                tree_edges.emplace_back(
                    static_cast<std::uint32_t>(parent_exit),
                    branch_id + branch_count
                );
            }
        }

        write_metadata_file(*target_function, static_cast<std::int32_t>(branch_count), tree_edges);

        Function* pen_function = get_or_create_pen_function(module);

        const bool emit_verify = std::getenv("FE_VERIFY") != nullptr;
        front_eval::emit_front_eval_wrapper(
            module, *target_function, dominator_tree,
            front_eval_cmps, fe_results, fe_ctx,
            branch_count, emit_verify
        );

        for (Instruction* instruction : condition_instructions) {
            auto* cmp_instruction = cast<CmpInst>(
                isa<BranchInst>(instruction)
                    ? cast<BranchInst>(instruction)->getCondition()
                    : cast<SelectInst>(instruction)->getCondition()
            );

            Value* lhs = cmp_instruction->getOperand(0);
            Value* rhs = cmp_instruction->getOperand(1);
            if (!is_supported_cmp_operand_type(lhs->getType()) ||
                !is_supported_cmp_operand_type(rhs->getType())) {
                report_fatal_error("unsupported comparison operand type");
            }

            IRBuilder<> builder(instruction);
            Value* lhs_as_double = convert_cmp_operand_to_double(
                builder,
                lhs,
                static_cast<std::uint32_t>(cmp_instruction->getPredicate())
            );
            Value* rhs_as_double = convert_cmp_operand_to_double(
                builder,
                rhs,
                static_cast<std::uint32_t>(cmp_instruction->getPredicate())
            );
            std::vector<Value*> call_arguments {
                lhs_as_double,
                rhs_as_double,
                ConstantInt::get(
                    Type::getInt32Ty(module.getContext()),
                    condition_id_by_instruction[instruction],
                    false
                ),
                ConstantInt::get(
                    Type::getInt32Ty(module.getContext()),
                    static_cast<std::uint32_t>(cmp_instruction->getPredicate()),
                    false
                ),
                ConstantInt::getBool(module.getContext(), isa<ICmpInst>(cmp_instruction)),
                cmp_instruction
            };
            builder.CreateCall(pen_function, call_arguments);

            if (emit_verify) {
                Function* fe_func = module.getFunction("__front_eval");
                if (fe_func) {
                    GlobalVariable* verify_actual = module.getGlobalVariable("__fe_verify_actual");
                    if (verify_actual) {
                        auto* gep = builder.CreateConstGEP1_32(
                            Type::getInt8Ty(module.getContext()), verify_actual,
                            condition_id_by_instruction[instruction]);
                        // Store taken_true+1 so that 0=not reached, 1=false, 2=true
                        auto* ext = builder.CreateZExt(cmp_instruction, Type::getInt8Ty(module.getContext()));
                        auto* plus1 = builder.CreateAdd(ext, ConstantInt::get(Type::getInt8Ty(module.getContext()), 1));
                        builder.CreateStore(plus1, gep);
                    }
                }
            }
        }

        create_uniform_entry_wrapper(module, *target_function);
        return true;
    }

    PreservedAnalyses run(Module& module, ModuleAnalysisManager&) {
        const bool changed = instrument(module);
        return changed ? PreservedAnalyses::none() : PreservedAnalyses::all();
    }
};

}  // namespace

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
    return {
        LLVM_PLUGIN_API_VERSION,
        "insert_cover",
        LLVM_VERSION_STRING,
        [](PassBuilder& pass_builder) {
            pass_builder.registerPipelineParsingCallback(
                [](StringRef name,
                   ModulePassManager& module_pass_manager,
                   ArrayRef<PassBuilder::PipelineElement>) {
                    if (name == "insert-cover") {
                        module_pass_manager.addPass(InsertCoverPass());
                        return true;
                    }
                    return false;
                }
            );
        }
    };
}
