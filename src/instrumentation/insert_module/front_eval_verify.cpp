#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>
#include <string>

#include "instrumentation/instrumentation_state.h"
#include "instrumentation/function_execution_state.h"
#include "instrumentation/insert_module/pen_runtime.h"
#include "task/generate_evaluate/GE_mark_state.h"

extern "C" {
    void __function_under_cover_entry(double* params);
}

extern unsigned char __fe_verify_taken[];
extern unsigned char __fe_verify_actual[];

int main(int argc, char** argv) {
    int num_inputs = 100;
    if (argc > 1) num_inputs = atoi(argv[1]);

    std::string result_path = "output/instrumentation_result.txt";
    initialize_instrumentation_state(result_path);

    uint64_t param_count = g_instrumentation_static.parameter_count;
    uint64_t branch_count = g_instrumentation_static.branch_count;
    uint64_t node_count = g_instrumentation_static.node_count;
    uint64_t leaf_count = g_instrumentation_static.leaf_count;

    if (param_count == 0 || branch_count == 0) {
        fprintf(stderr, "instrumentation state not initialized (param_count=%lu, branch_count=%lu)\n",
                (unsigned long)param_count, (unsigned long)branch_count);
        return 1;
    }

    g_function_execution_state.initialize(
        static_cast<std::uint32_t>(node_count),
        static_cast<std::uint32_t>(leaf_count));
    g_instrumentation_runtime.covered_node_flags.assign(node_count, 0);
    g_instrumentation_runtime.covered_node_count = 0;
    g_GE_mark_state.initialize(static_cast<std::uint32_t>(node_count));

    fprintf(stderr, "param_count=%lu branch_count=%lu node_count=%lu leaf_count=%lu\n",
            (unsigned long)param_count, (unsigned long)branch_count,
            (unsigned long)node_count, (unsigned long)leaf_count);

    std::mt19937_64 rng(42);
    std::uniform_real_distribution<double> dist(-1e6, 1e6);

    int mismatches = 0;
    int total_checks = 0;

    for (int iter = 0; iter < num_inputs; ++iter) {
        std::vector<double> params(param_count);
        for (uint64_t i = 0; i < param_count; ++i)
            params[i] = dist(rng);

        memset(__fe_verify_taken, 0, branch_count);
        memset(__fe_verify_actual, 0, branch_count);

        g_sample_execution_mode = sample_execution_mode::generate_scoring;
        g_function_execution_state.clear();
        g_GE_mark_state.clear();

        __function_under_cover_entry(params.data());

        for (uint64_t b = 0; b < branch_count; ++b) {
            // Encoding: 0=not reached, 1=false, 2=true
            if (__fe_verify_actual[b] == 0)
                continue;  // branch not reached in actual execution
            if (__fe_verify_taken[b] == 0) {
                // front-eval didn't compute this branch but actual did.
                // This is expected for non-front-evaluable branches.
                continue;
            }
            total_checks++;
            if (__fe_verify_taken[b] != __fe_verify_actual[b]) {
                mismatches++;
                if (mismatches <= 10) {
                    fprintf(stderr, "MISMATCH br_id=%lu: front=%d actual=%d (input: ",
                            (unsigned long)b,
                            (int)__fe_verify_taken[b],
                            (int)__fe_verify_actual[b]);
                    for (uint64_t p = 0; p < param_count; ++p)
                        fprintf(stderr, "%.17g ", params[p]);
                    fprintf(stderr, ")\n");
                }
            }
        }
    }

    fprintf(stderr, "=== Consistency check complete ===\n");
    fprintf(stderr, "Inputs: %d, Total checks: %d, Mismatches: %d\n",
            num_inputs, total_checks, mismatches);
    return mismatches > 0 ? 1 : 0;
}
