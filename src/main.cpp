#include "instrumentation/instrumentation_state.h"
#include "process/allocation_experiment_process.h"
#include "process/components/optimizer/kernel/options.h"
#include "process/worker_process.h"
#include "shared/config.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"
#include "utils/output_paths.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <poll.h>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

namespace {

constexpr std::uint64_t k_default_base_seed = 42;

void print_usage(const char* program_name) {
    std::fprintf(
        stderr,
        "usage: %s"
        " [--base-seed <u64>]"
        " [--target-coverage-ratio <double>]"
        " [--time-limit-seconds <double>]"
        " [--process-count <u32>]\n",
        program_name
    );
}

std::uint32_t select_total_process_count() {
    return std::max(2u, std::thread::hardware_concurrency());
}

bool parse_u64_argument(
    const char* argument_name,
    const char* argument_value,
    std::uint64_t& output_value
) {
    try {
        output_value = std::stoull(argument_value);
        return true;
    } catch (const std::exception&) {
        std::fprintf(stderr, "invalid %s: %s\n", argument_name, argument_value);
        return false;
    }
}

bool parse_u32_argument(
    const char* argument_name,
    const char* argument_value,
    std::uint32_t& output_value
) {
    std::uint64_t parsed_value = 0;
    if (!parse_u64_argument(argument_name, argument_value, parsed_value)) {
        return false;
    }
    if (parsed_value > static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max())) {
        std::fprintf(stderr, "invalid %s: %s\n", argument_name, argument_value);
        return false;
    }
    output_value = static_cast<std::uint32_t>(parsed_value);
    return true;
}

bool parse_double_argument(
    const char* argument_name,
    const char* argument_value,
    double& output_value
) {
    try {
        output_value = std::stod(argument_value);
    } catch (const std::exception&) {
        std::fprintf(stderr, "invalid %s: %s\n", argument_name, argument_value);
        return false;
    }

    if (!std::isfinite(output_value)) {
        std::fprintf(stderr, "invalid %s: %s\n", argument_name, argument_value);
        return false;
    }
    return true;
}

bool worker_exit_succeeded(int status) {
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

struct worker_pipe_state {
    pid_t child_pid = -1;
    int read_fd = -1;
    int write_fd = -1;
    bool pipe_closed = false;
    bool child_reaped = false;
    std::string raw_payload;
};

std::uint64_t load_now_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

bool write_text_file(const char* path, std::string_view content) {
    std::ofstream output(path, std::ios::trunc);
    if (!output.is_open()) {
        return false;
    }
    output.write(content.data(), static_cast<std::streamsize>(content.size()));
    return static_cast<bool>(output);
}

void append_shifted_inputs_for_coverage_output(
    std::string_view process_inputs_for_coverage_output,
    std::uint64_t process_start_ns,
    std::string& merged_inputs_for_coverage_output
) {
    constexpr std::string_view k_trigger_time_prefix = "trigger_time_ns=";
    constexpr std::string_view k_trigger_elapsed_prefix = "trigger_elapsed_ns=";

    std::size_t current_offset = 0;
    while (current_offset < process_inputs_for_coverage_output.size()) {
        const std::size_t line_end = process_inputs_for_coverage_output.find('\n', current_offset);
        const std::size_t line_size =
            line_end == std::string_view::npos
                ? process_inputs_for_coverage_output.size() - current_offset
                : line_end - current_offset;
        const std::string_view line =
            process_inputs_for_coverage_output.substr(current_offset, line_size);

        if (line.rfind(k_trigger_time_prefix, 0) == 0) {
            const std::size_t value_begin = k_trigger_time_prefix.size();
            const std::size_t value_end = line.find(' ', value_begin);
            if (value_end != std::string_view::npos) {
                const std::string_view raw_time_text =
                    line.substr(value_begin, value_end - value_begin);
                try {
                    const std::uint64_t trigger_time_ns =
                        static_cast<std::uint64_t>(std::stoull(std::string(raw_time_text)));
                    const std::uint64_t trigger_elapsed_ns =
                        trigger_time_ns > process_start_ns
                            ? trigger_time_ns - process_start_ns
                            : 0;
                    merged_inputs_for_coverage_output.append(k_trigger_elapsed_prefix);
                    merged_inputs_for_coverage_output.append(
                        std::to_string(trigger_elapsed_ns)
                    );
                    merged_inputs_for_coverage_output.append(
                        line.substr(value_end)
                    );
                    merged_inputs_for_coverage_output.push_back('\n');
                } catch (const std::exception&) {
                    merged_inputs_for_coverage_output.append(line);
                    merged_inputs_for_coverage_output.push_back('\n');
                }
            } else {
                merged_inputs_for_coverage_output.append(line);
                merged_inputs_for_coverage_output.push_back('\n');
            }
        } else {
            merged_inputs_for_coverage_output.append(line);
            merged_inputs_for_coverage_output.push_back('\n');
        }

        if (line_end == std::string_view::npos) {
            break;
        }
        current_offset = line_end + 1;
    }
}

bool prepare_output_directory() {
    std::error_code error_code;
    std::filesystem::create_directories(
        std::filesystem::path(k_inputs_for_coverage_path).parent_path(),
        error_code
    );
    if (error_code) {
        return false;
    }

    for (const char* path : {
             k_inputs_for_coverage_path,
             k_no_selectable_events_path,
             k_coverage_run_summary_path,
         }) {
        std::ofstream output(path, std::ios::trunc);
        if (!output.is_open()) {
            return false;
        }
    }
    return true;
}

bool read_available_pipe_bytes(worker_pipe_state& pipe_state) {
    std::array<char, 4096> read_buffer {};
    while (true) {
        const ssize_t read_size = read(
            pipe_state.read_fd,
            read_buffer.data(),
            read_buffer.size()
        );
        if (read_size > 0) {
            pipe_state.raw_payload.append(
                read_buffer.data(),
                static_cast<std::size_t>(read_size)
            );
            continue;
        }
        if (read_size == 0) {
            close(pipe_state.read_fd);
            pipe_state.read_fd = -1;
            pipe_state.pipe_closed = true;
            return true;
        }
        if (errno == EINTR) {
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return true;
        }
        return false;
    }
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
    const std::string instrumentation_result_path = k_instrumentation_result_path;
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
    double target_coverage_ratio = g_target_coverage_ratio;
    double time_limit_seconds =
        static_cast<double>(g_project_time_limit_ns) / 1e9;
    std::uint32_t total_process_count = select_total_process_count();

    for (int argument_index = 1; argument_index < argc; ++argument_index) {
        const std::string_view argument = argv[argument_index];
        if (argument_index + 1 >= argc) {
            std::fprintf(stderr, "missing value for %s\n", argv[argument_index]);
            return 1;
        }
        const char* argument_value = argv[argument_index + 1];

        if (argument == "--base-seed") {
            if (!parse_u64_argument("base-seed", argument_value, base_seed)) {
                return 1;
            }
        } else if (argument == "--target-coverage-ratio") {
            if (!parse_double_argument(
                    "target-coverage-ratio",
                    argument_value,
                    target_coverage_ratio
                )) {
                return 1;
            }
        } else if (argument == "--time-limit-seconds") {
            if (!parse_double_argument(
                    "time-limit-seconds",
                    argument_value,
                    time_limit_seconds
                )) {
                return 1;
            }
            if (time_limit_seconds < 0.0) {
                std::fprintf(stderr, "invalid time-limit-seconds: %s\n", argument_value);
                return 1;
            }
        } else if (argument == "--process-count") {
            if (!parse_u32_argument(
                    "process-count",
                    argument_value,
                    total_process_count
                )) {
                return 1;
            }
            if (total_process_count == 0) {
                std::fprintf(stderr, "invalid process-count: %s\n", argument_value);
                return 1;
            }
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", argv[argument_index]);
            print_usage(argv[0]);
            return 1;
        }

        argument_index += 1;
    }

    const long double project_time_limit_ns_ld =
        static_cast<long double>(time_limit_seconds) * 1'000'000'000.0L;
    if (project_time_limit_ns_ld >
        static_cast<long double>(std::numeric_limits<std::uint64_t>::max())) {
        std::fprintf(
            stderr,
            "invalid time-limit-seconds: %.17g\n",
            time_limit_seconds
        );
        return 1;
    }

    g_target_coverage_ratio = target_coverage_ratio;
    g_project_time_limit_ns = static_cast<std::uint64_t>(project_time_limit_ns_ld);

    initialize_instrumentation_state(instrumentation_result_path);

    if (!prepare_output_directory()) {
        std::fprintf(stderr, "failed to prepare output directory\n");
        return 1;
    }

    shared_state* shared = shared_state::create_shared_mapping(
        g_instrumentation_static.node_count,
        g_instrumentation_static.leaf_count
    );

    generate_evaluate_shared_state* shared_generate =
        generate_evaluate_shared_state::create_shared_mapping(
            total_process_count,
            static_cast<std::uint32_t>(g_instrumentation_static.leaf_count)
        );

    const std::uint64_t process_start_ns = load_now_ns();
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

    const std::uint32_t actual_total_process_count = shared_generate->total_process_count;
    const std::uint32_t worker_count = actual_total_process_count - 1;
    std::vector<pid_t> child_pids;
    child_pids.reserve(worker_count);
    std::vector<worker_pipe_state> worker_pipe_states(
        static_cast<std::size_t>(worker_count)
    );

    for (std::uint32_t worker_index = 0; worker_index < worker_count; ++worker_index) {
        int pipe_fds[2] = {-1, -1};
        if (pipe(pipe_fds) != 0) {
            std::fprintf(stderr, "pipe failed: %s\n", std::strerror(errno));
            cleanup_after_fork_failure(*shared, child_pids);
            shared_generate->destroy_shared_mapping();
            shared->destroy_shared_mapping();
            return 1;
        }
        const pid_t child_pid = fork();
        if (child_pid < 0) {
            std::fprintf(stderr, "fork failed: %s\n", std::strerror(errno));
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            cleanup_after_fork_failure(*shared, child_pids);
            shared_generate->destroy_shared_mapping();
            shared->destroy_shared_mapping();
            return 1;
        }

        if (child_pid == 0) {
            close(pipe_fds[0]);
            const std::uint32_t process_id = worker_index + 1;
            const std::uint64_t process_seed = base_seed + process_id;
            try {
                worker_process process(
                    *shared,
                    *shared_generate,
                    process_seed,
                    process_id,
                    process_deadline_ns,
                    target_covered_node_count
                );
                process.process();
                process.write_result_output_payload_to_fd(pipe_fds[1]);
                close(pipe_fds[1]);
                _exit(0);
            } catch (const std::exception& exception) {
                std::fprintf(stderr, "worker process %u failed: %s\n", process_id, exception.what());
            } catch (...) {
                std::fprintf(stderr, "worker process %u failed with unknown exception\n", process_id);
            }
            close(pipe_fds[1]);
            _exit(1);
        }

        child_pids.push_back(child_pid);
        close(pipe_fds[1]);
        worker_pipe_states[worker_index].child_pid = child_pid;
        worker_pipe_states[worker_index].read_fd = pipe_fds[0];
        worker_pipe_states[worker_index].write_fd = -1;
        const int current_flags = fcntl(pipe_fds[0], F_GETFL, 0);
        if (current_flags >= 0) {
            (void)fcntl(pipe_fds[0], F_SETFL, current_flags | O_NONBLOCK);
        }
    }

    int exit_code = 0;
    std::string parent_inputs_for_coverage_output;
    std::string parent_no_selectable_events_output;
    try {
        allocation_experiment_process process(
            *shared,
            *shared_generate,
            base_seed,
            0,
            process_deadline_ns,
            target_covered_node_count
        );
        process.process();
        process.append_local_process_output_to(
            parent_inputs_for_coverage_output,
            parent_no_selectable_events_output
        );
    } catch (const std::exception& exception) {
        std::fprintf(stderr, "allocation_experiment_process failed: %s\n", exception.what());
        exit_code = 1;
    } catch (...) {
        std::fprintf(stderr, "allocation_experiment_process failed with unknown exception\n");
        exit_code = 1;
    }

    const std::uint64_t search_end_ns = load_now_ns();
    shared->request_shutdown();

    std::size_t remaining_open_pipe_count = worker_pipe_states.size();
    std::size_t remaining_child_count = worker_pipe_states.size();
    while (remaining_open_pipe_count > 0 || remaining_child_count > 0) {
        std::vector<pollfd> poll_fds;
        std::vector<std::size_t> poll_index_to_worker_index;
        poll_fds.reserve(remaining_open_pipe_count);
        poll_index_to_worker_index.reserve(remaining_open_pipe_count);

        for (std::size_t worker_index = 0; worker_index < worker_pipe_states.size(); ++worker_index) {
            if (worker_pipe_states[worker_index].pipe_closed) {
                continue;
            }
            poll_fds.push_back(
                pollfd {
                    worker_pipe_states[worker_index].read_fd,
                    static_cast<short>(POLLIN | POLLHUP | POLLERR),
                    0
                }
            );
            poll_index_to_worker_index.push_back(worker_index);
        }

        if (!poll_fds.empty()) {
            const int poll_result = poll(
                poll_fds.data(),
                static_cast<nfds_t>(poll_fds.size()),
                50
            );
            if (poll_result < 0 && errno != EINTR) {
                exit_code = 1;
            }
            if (poll_result > 0) {
                for (std::size_t poll_index = 0; poll_index < poll_fds.size(); ++poll_index) {
                    if (poll_fds[poll_index].revents == 0) {
                        continue;
                    }
                    worker_pipe_state& pipe_state =
                        worker_pipe_states[poll_index_to_worker_index[poll_index]];
                    if (!read_available_pipe_bytes(pipe_state)) {
                        exit_code = 1;
                        close(pipe_state.read_fd);
                        pipe_state.read_fd = -1;
                        pipe_state.pipe_closed = true;
                    }
                    if (pipe_state.pipe_closed) {
                        remaining_open_pipe_count -= 1;
                    }
                }
            }
        }

        for (worker_pipe_state& pipe_state : worker_pipe_states) {
            if (pipe_state.child_reaped) {
                continue;
            }
            int status = 0;
            const pid_t wait_result = waitpid(
                pipe_state.child_pid,
                &status,
                WNOHANG
            );
            if (wait_result == 0) {
                continue;
            }
            if (wait_result < 0) {
                if (errno == EINTR) {
                    continue;
                }
                exit_code = 1;
                pipe_state.child_reaped = true;
                remaining_child_count -= 1;
                continue;
            }
            if (!worker_exit_succeeded(status)) {
                exit_code = 1;
            }
            pipe_state.child_reaped = true;
            remaining_child_count -= 1;
        }
    }

    const std::uint64_t covered_all_count = shared->load_covered_all_count();

    std::vector<std::string> inputs_for_coverage_output_by_process(
        static_cast<std::size_t>(actual_total_process_count)
    );
    std::vector<std::string> no_selectable_events_output_by_process(
        static_cast<std::size_t>(actual_total_process_count)
    );
    inputs_for_coverage_output_by_process[0] = std::move(parent_inputs_for_coverage_output);
    no_selectable_events_output_by_process[0] = std::move(parent_no_selectable_events_output);

    for (std::size_t worker_index = 0; worker_index < worker_pipe_states.size(); ++worker_index) {
        if (!base_process::append_result_output_payload_from_bytes(
                worker_pipe_states[worker_index].raw_payload.data(),
                worker_pipe_states[worker_index].raw_payload.size(),
                inputs_for_coverage_output_by_process[worker_index + 1],
                no_selectable_events_output_by_process[worker_index + 1]
            )) {
            exit_code = 1;
        }
    }

    std::string merged_inputs_for_coverage_output;
    std::string merged_no_selectable_events_output;
    for (std::uint32_t process_id = 0; process_id < actual_total_process_count; ++process_id) {
        merged_inputs_for_coverage_output.append("=== process_id=");
        merged_inputs_for_coverage_output.append(std::to_string(process_id));
        merged_inputs_for_coverage_output.append(" begin ===\n");
        append_shifted_inputs_for_coverage_output(
            inputs_for_coverage_output_by_process[process_id],
            process_start_ns,
            merged_inputs_for_coverage_output
        );
        merged_inputs_for_coverage_output.append("=== process_id=");
        merged_inputs_for_coverage_output.append(std::to_string(process_id));
        merged_inputs_for_coverage_output.append(" end ===\n");
        merged_no_selectable_events_output.append(
            no_selectable_events_output_by_process[process_id]
        );
    }

    const bool reached_target = covered_all_count >= target_covered_node_count;
    const double coverage_ratio =
        g_instrumentation_static.node_count == 0
            ? 0.0
            : static_cast<double>(covered_all_count) /
                  static_cast<double>(g_instrumentation_static.node_count);
    const double total_runtime_seconds =
        static_cast<double>(search_end_ns - process_start_ns) / 1e9;

    std::string coverage_run_summary_output;
    coverage_run_summary_output.append("reached_target=");
    coverage_run_summary_output.append(reached_target ? "1" : "0");
    coverage_run_summary_output.push_back('\n');
    coverage_run_summary_output.append("covered_all_count=");
    coverage_run_summary_output.append(std::to_string(covered_all_count));
    coverage_run_summary_output.push_back('\n');
    coverage_run_summary_output.append("target_covered_node_count=");
    coverage_run_summary_output.append(std::to_string(target_covered_node_count));
    coverage_run_summary_output.push_back('\n');
    coverage_run_summary_output.append("coverage_ratio=");
    coverage_run_summary_output.append(std::to_string(coverage_ratio));
    coverage_run_summary_output.push_back('\n');
    coverage_run_summary_output.append("total_runtime_seconds=");
    coverage_run_summary_output.append(std::to_string(total_runtime_seconds));
    coverage_run_summary_output.push_back('\n');

    if (!write_text_file(k_inputs_for_coverage_path, merged_inputs_for_coverage_output) ||
        !write_text_file(k_no_selectable_events_path, merged_no_selectable_events_output) ||
        !write_text_file(k_coverage_run_summary_path, coverage_run_summary_output)) {
        std::fprintf(stderr, "failed to write output files\n");
        exit_code = 1;
    }

    std::fwrite(
        coverage_run_summary_output.data(),
        1,
        coverage_run_summary_output.size(),
        stdout
    );

    shared_generate->destroy_shared_mapping();
    shared->destroy_shared_mapping();
    return exit_code;
}
