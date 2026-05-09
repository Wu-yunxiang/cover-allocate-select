#include "instrumentation/instrumentation_state.h"
#include "process/allocation_experiment_process.h"
#include "process/components/optimizer/kernel/options.h"
#include "process/worker_process.h"
#include "shared/config.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

namespace {

constexpr std::uint64_t k_default_base_seed = 1;

void print_usage(const char* program_name) {
    std::fprintf(
        stderr,
        "usage: %s <instrumentation_result_path> [base_seed]\n",
        program_name
    );
}

std::uint32_t select_total_process_count() {
    return std::max(2u, std::thread::hardware_concurrency());
}

bool worker_exit_succeeded(int status) {
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

void cleanup_after_fork_failure(
    shared_state& shared,
    const std::vector<pid_t>& child_pids
) {
    shared.request_shutdown();
    for (pid_t child_pid : child_pids) {
        if (child_pid <= 0) {
            continue;
        }
        int status = 0;
        while (waitpid(child_pid, &status, 0) < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        print_usage(argv[0]);
        return 1;
    }

    const std::string instrumentation_result_path = argv[1];
    {
        std::ifstream input(instrumentation_result_path);
        if (!input.is_open()) {
            std::fprintf(
                stderr,
                "failed to open instrumentation result file: %s\n",
                instrumentation_result_path.c_str()
            );
            return 1;
        }
    }

    std::uint64_t base_seed = k_default_base_seed;
    if (argc == 3) {
        try {
            base_seed = std::stoull(argv[2]);
        } catch (const std::exception&) {
            std::fprintf(stderr, "invalid base_seed: %s\n", argv[2]);
            return 1;
        }
    }

    initialize_instrumentation_state(instrumentation_result_path);

    shared_state* shared = shared_state::create_shared_mapping(
        g_instrumentation_static.node_count,
        g_instrumentation_static.leaf_count
    );

    generate_evaluate_shared_state* shared_generate =
        generate_evaluate_shared_state::create_shared_mapping(
            select_total_process_count(),
            static_cast<std::uint32_t>(g_instrumentation_static.leaf_count)
        );

    const std::uint64_t process_start_ns = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
    const std::uint64_t process_deadline_ns = process_start_ns + g_project_time_limit_ns;
    const double clamped_coverage_ratio = std::clamp(g_target_coverage_ratio, 0.0, 1.0);
    const std::uint64_t target_covered_node_count = static_cast<std::uint64_t>(std::ceil(
        clamped_coverage_ratio * static_cast<double>(g_instrumentation_static.node_count)
    ));
    optimizer_kernel::optimizer_options optimizer_options =
        optimizer_kernel::make_default_optimizer_options(
            static_cast<std::size_t>(g_instrumentation_static.parameter_count)
        );
    optimizer_kernel::g_optimizer_options = &optimizer_options;

    const std::uint32_t total_process_count = shared_generate->total_process_count;
    const std::uint32_t worker_count = total_process_count - 1;
    std::vector<pid_t> child_pids;
    child_pids.reserve(worker_count);

    for (std::uint32_t worker_index = 0; worker_index < worker_count; ++worker_index) {
        const pid_t child_pid = fork();
        if (child_pid < 0) {
            std::fprintf(stderr, "fork failed: %s\n", std::strerror(errno));
            cleanup_after_fork_failure(*shared, child_pids);
            shared_generate->destroy_shared_mapping();
            shared->destroy_shared_mapping();
            return 1;
        }

        if (child_pid == 0) {
            const std::uint32_t process_id = worker_index + 1;
            const std::uint64_t process_seed = base_seed + process_id;
            try {
                worker_process process(*shared, *shared_generate, process_seed, process_id);
                process.process(process_deadline_ns, target_covered_node_count);
                _exit(0);
            } catch (const std::exception& exception) {
                std::fprintf(stderr, "worker process %u failed: %s\n", process_id, exception.what());
            } catch (...) {
                std::fprintf(stderr, "worker process %u failed with unknown exception\n", process_id);
            }
            _exit(1);
        }

        child_pids.push_back(child_pid);
    }

    int exit_code = 0;
    try {
        allocation_experiment_process process(*shared, *shared_generate, base_seed, 0);
        process.process(process_deadline_ns, target_covered_node_count);
    } catch (const std::exception& exception) {
        std::fprintf(stderr, "allocation_experiment_process failed: %s\n", exception.what());
        exit_code = 1;
    } catch (...) {
        std::fprintf(stderr, "allocation_experiment_process failed with unknown exception\n");
        exit_code = 1;
    }

    shared->request_shutdown();
    for (pid_t child_pid : child_pids) {
        int status = 0;
        while (waitpid(child_pid, &status, 0) < 0) {
            if (errno == EINTR) {
                continue;
            }
            exit_code = 1;
            break;
        }
        if (!worker_exit_succeeded(status)) {
            exit_code = 1;
        }
    }

    shared_generate->destroy_shared_mapping();
    shared->destroy_shared_mapping();
    return exit_code;
}
