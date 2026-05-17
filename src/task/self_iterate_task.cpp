#include "task/self_iterate_task.h"

#include "instrumentation/instrumentation_state.h"
#include "utils/seed_generator.h"

#include <vector>

self_iterate_task::self_iterate_task(
    input_generator& generator_ref,
    optimizer& optimizer_ref,
    std::uint64_t& self_iterate_count_ref,
    std::uint64_t target_covered_node_count
)
    : generator(generator_ref),
      optimizer_instance(optimizer_ref),
      current_uncovered_leaf_ids(g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids),
      engine(g_seed_generator->next_seed()),
      self_iterate_count(self_iterate_count_ref),
      target_covered_node_count(target_covered_node_count) {}

self_iterate_run_result self_iterate_task::run(
    std::uint64_t time_limit_ns,
    std::uint64_t sync_segment_ns,
    const std::function<void()>& sync_mid_run
) {
    self_iterate_run_result run_result {};
    std::vector<double> generated_input_buffer(
        optimizer_instance.load_parameter_count(),
        0.0
    );
    std::size_t last_sync_segment_index = 0;

    while (run_result.elapsed_ns < time_limit_ns) {
        if (g_instrumentation_runtime.covered_node_count >= target_covered_node_count) {
            return run_result;
        }

        if (current_uncovered_leaf_ids.empty()) {
            return run_result;
        }

        generator.next_input(generated_input_buffer.data());

        std::uniform_int_distribution<std::size_t> distribution(
            0,
            current_uncovered_leaf_ids.size() - 1
        );
        const std::uint32_t target_id = current_uncovered_leaf_ids[distribution(engine)];

        const optimization_result optimizer_result = optimizer_instance.run(
            target_id,
            generated_input_buffer.data()
        );

        run_result.elapsed_ns += optimizer_result.elapsed_ns;
        run_result.self_iterate_count_delta += 1;
        self_iterate_count += 1;

        const std::size_t current_sync_segment_index = static_cast<std::size_t>(run_result.elapsed_ns / sync_segment_ns);
        if (current_sync_segment_index > last_sync_segment_index) {
            sync_mid_run();
            last_sync_segment_index = current_sync_segment_index;
        }
    }

    return run_result;
}
