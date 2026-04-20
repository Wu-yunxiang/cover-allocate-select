#include "task/guided_iterate_task.h"

#include <cassert>

guided_iterate_task::guided_iterate_task(
    shared_state& shared_ref,
    optimizer& optimizer_ref,
    decision_selector& decision_selector_ref,
    std::size_t parameter_count
)
    : shared(shared_ref),
      optimizer_instance(optimizer_ref),
      decision_selector_instance(decision_selector_ref),
      selected_input_buffer(parameter_count, 0.0) {}

guided_iterate_run_result guided_iterate_task::run(std::uint64_t time_limit_ns) {
    guided_iterate_run_result run_result {};
    std::uint64_t elapsed_ns = 0;
    std::vector<target_history_entry> target_history_snapshot;

    decision_selector_instance.update_covered_targets();
    shared.load_target_history(target_history_snapshot);
    decision_selector_instance.refresh_from_history(target_history_snapshot);

    while (elapsed_ns < time_limit_ns) {
        std::uint32_t target_id = 0;
        double current_score = 0.0;
        const bool popped = decision_selector_instance.select_target_input(
            target_id,
            selected_input_buffer.data(),
            current_score
        );
        assert(popped);
        (void)current_score;

        const optimization_result optimizer_result = optimizer_instance.run(
            target_id,
            selected_input_buffer.data()
        );

        decision_selector_instance.update_after_iteration(
            target_id,
            0.0,
            shared.load_experiment_mode_enabled() && !optimizer_result.succeeded
        );

        elapsed_ns += optimizer_result.elapsed_ns;
        run_result.guided_iterate_count_delta += 1;
        if (optimizer_result.elapsed_ns > time_limit_ns) {
            run_result.need_larger_base_slice = true;
        }
    }

    decision_selector_instance.commit_history_updates();
    return run_result;
}
