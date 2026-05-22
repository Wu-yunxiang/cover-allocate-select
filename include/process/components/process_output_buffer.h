#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

enum class effective_input_source {
    generator,
    optimizer,
};

class process_output_buffer {
public:
    static constexpr std::size_t k_expected_no_selectable_event_count = 10;

    process_output_buffer(std::size_t parameter_count, std::uint64_t node_count);

    void set_core_execution_start_ns(std::uint64_t core_execution_start_ns_value);
    std::uint64_t load_last_new_coverage_core_execution_elapsed_ns() const;

    void append_inputs_for_coverage(
        effective_input_source source,
        std::uint32_t new_global_covered_count,
        const double* input_values
    );
    void append_no_selectable_event(
        std::uint32_t process_id,
        std::uint64_t run_round_count
    );
    void append_to(
        std::string& merged_inputs_for_coverage_output,
        std::string& merged_no_selectable_events_output
    ) const;
    void serialize_to_bytes(std::string& out_payload) const;
    static bool append_deserialized_payload(
        const char* payload,
        std::size_t payload_size,
        std::uint64_t& out_last_new_coverage_core_execution_elapsed_ns,
        std::string& merged_inputs_for_coverage_output,
        std::string& merged_no_selectable_events_output
    );

private:
    std::size_t parameter_count = 0;
    std::uint64_t core_execution_start_ns = 0;
    std::uint64_t last_new_coverage_core_execution_elapsed_ns = 0;
    std::string inputs_for_coverage_output;
    std::string no_selectable_events_output;
};
