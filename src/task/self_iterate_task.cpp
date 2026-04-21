#include "task/self_iterate_task.h"

#include <vector>

self_iterate_task::self_iterate_task(
    input_generator& generator_ref,
    optimizer& optimizer_ref,
    instrumentation_runtime_state& instrumentation_runtime_ref,
    std::uint64_t seed,
    std::uint64_t& self_iterate_count_ref
)
    : generator(generator_ref),
      optimizer_instance(optimizer_ref),
      instrumentation_runtime(instrumentation_runtime_ref),
      engine(seed),
      self_iterate_count(self_iterate_count_ref) {}

self_iterate_run_result self_iterate_task::run(
    std::uint64_t time_limit_ns,
    bool& need_larger_base_slice
) {
    self_iterate_run_result run_result {};
    std::vector<double> generated_input_buffer(
        optimizer_instance.load_parameter_count(),
        0.0
    );

    while (run_result.elapsed_ns < time_limit_ns) {
        const std::vector<std::uint32_t>& uncovered_leaf_ids =
            instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
        if (uncovered_leaf_ids.empty()) {
            return run_result;
        }

        generator.next_input(generated_input_buffer.data());

        std::uniform_int_distribution<std::size_t> distribution(
            0,
            uncovered_leaf_ids.size() - 1
        );
        const std::uint32_t target_id = uncovered_leaf_ids[distribution(engine)];

        const optimization_result optimizer_result = optimizer_instance.run(
            target_id,
            generated_input_buffer.data()
        );

        run_result.elapsed_ns += optimizer_result.elapsed_ns;
        run_result.self_iterate_count_delta += 1;
        self_iterate_count += 1;
        if (optimizer_result.elapsed_ns > time_limit_ns) {
            need_larger_base_slice = true;
        }
    }

    return run_result;
}
