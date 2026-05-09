#include "instrumentation/insert_module/cmp_encoding.h"

#include "llvm/BinaryFormat/Dwarf.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DebugInfoMetadata.h"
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

#include <cstdint>
#include <fstream>
#include <functional>
#include <map>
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

cl::opt<std::string> meta_output(
    "meta-output",
    cl::desc("Specify instrumentation metadata output path"),
    cl::init("output/instrumentation_result.txt"),
    cl::value_desc("path")
);

constexpr std::int32_t k_root_parent = -1;

DIType* unwrap_di_type(DIType* type) {
    while (auto* derived_type = dyn_cast_or_null<DIDerivedType>(type)) {
        type = derived_type->getBaseType();
    }
    return type;
}

std::vector<bool> load_unsigned_parameter_flags(const Function& function) {
    std::vector<bool> unsigned_flags(function.arg_size(), false);

    const DISubprogram* subprogram = function.getSubprogram();
    if (subprogram == nullptr) {
        return unsigned_flags;
    }

    const auto* subroutine_type = dyn_cast_or_null<DISubroutineType>(subprogram->getType());
    if (subroutine_type == nullptr) {
        return unsigned_flags;
    }

    DITypeRefArray type_array = subroutine_type->getTypeArray();
    if (type_array.size() < function.arg_size() + 1) {
        return unsigned_flags;
    }

    for (std::size_t parameter_index = 0; parameter_index < function.arg_size(); ++parameter_index) {
        DIType* parameter_type = unwrap_di_type(type_array[parameter_index + 1]);
        const auto* basic_type = dyn_cast_or_null<DIBasicType>(parameter_type);
        if (basic_type == nullptr) {
            continue;
        }

        const unsigned encoding = basic_type->getEncoding();
        unsigned_flags[parameter_index] =
            encoding == dwarf::DW_ATE_unsigned ||
            encoding == dwarf::DW_ATE_unsigned_char;
    }

    return unsigned_flags;
}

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
    create_parent_directory_for_output(meta_output);

    std::ofstream output(meta_output);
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
    const std::vector<bool> unsigned_parameter_flags = load_unsigned_parameter_flags(target_function);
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
        std::function<void(DomTreeNode*, std::int32_t)> dfs_assign_parent =
            [&](DomTreeNode* node, std::int32_t current_parent_exit) {
                BasicBlock* block = node->getBlock();
                std::int32_t block_parent_exit = current_parent_exit;

                if (node->getIDom() != nullptr) {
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
