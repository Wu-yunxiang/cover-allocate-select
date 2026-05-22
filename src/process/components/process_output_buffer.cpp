#include "process/components/process_output_buffer.h"
#include "utils/time_utils.h"

#include <cstring>
#include <string_view>

namespace {

constexpr std::string_view k_inputs_for_coverage_time_prefix =
    "core_execution_elapsed_ns=";
constexpr std::string_view k_inputs_for_coverage_source_prefix =
    " source=";
constexpr std::string_view k_inputs_for_coverage_count_prefix =
    " new_global_covered_count=";
constexpr std::string_view k_inputs_for_coverage_input_prefix = " input=";
constexpr char k_inputs_for_coverage_suffix = '\n';
constexpr std::string_view k_no_selectable_prefix = "process_id=";
constexpr std::string_view k_no_selectable_middle = " run_round_count=";
constexpr char k_no_selectable_suffix = '\n';

constexpr std::string_view k_generator_source_name = "generator";
constexpr std::string_view k_optimizer_source_name = "optimizer";

void append_u64_bytes(std::string& output, std::uint64_t value) {
    output.append(
        reinterpret_cast<const char*>(&value),
        reinterpret_cast<const char*>(&value) + sizeof(value)
    );
}

bool read_u64_bytes(
    const char*& current,
    std::size_t& remaining_size,
    std::uint64_t& output
) {
    if (remaining_size < sizeof(output)) {
        return false;
    }
    std::memcpy(&output, current, sizeof(output));
    current += sizeof(output);
    remaining_size -= sizeof(output);
    return true;
}

std::string_view load_effective_input_source_name(effective_input_source source) {
    return source == effective_input_source::generator
               ? k_generator_source_name
               : k_optimizer_source_name;
}

}  // namespace

process_output_buffer::process_output_buffer(
    std::size_t parameter_count,
    std::uint64_t node_count
)
    : parameter_count(parameter_count) {
    const std::size_t inputs_for_coverage_template_length =
        k_inputs_for_coverage_time_prefix.size() +
        k_inputs_for_coverage_source_prefix.size() +
        k_optimizer_source_name.size() +
        k_inputs_for_coverage_count_prefix.size() +
        k_inputs_for_coverage_input_prefix.size() +
        (parameter_count > 0 ? parameter_count - 1 : 0) + 1;
    const std::size_t no_selectable_template_length =
        k_no_selectable_prefix.size() +
        k_no_selectable_middle.size() + 1;

    inputs_for_coverage_output.reserve(
        static_cast<std::size_t>(node_count) * inputs_for_coverage_template_length
    );
    no_selectable_events_output.reserve(
        k_expected_no_selectable_event_count * no_selectable_template_length
    );
}

void process_output_buffer::set_core_execution_start_ns(
    std::uint64_t core_execution_start_ns_value
) {
    core_execution_start_ns = core_execution_start_ns_value;
}

std::uint64_t process_output_buffer::load_last_new_coverage_core_execution_elapsed_ns() const {
    return last_new_coverage_core_execution_elapsed_ns;
}

void process_output_buffer::append_inputs_for_coverage(
    effective_input_source source,
    std::uint32_t new_global_covered_count,
    const double* input_values
) {
    const std::uint64_t now_ns = steady_clock_now_ns();
    const std::uint64_t core_execution_elapsed_ns =
        now_ns > core_execution_start_ns ? now_ns - core_execution_start_ns : 0;
    last_new_coverage_core_execution_elapsed_ns = core_execution_elapsed_ns;
    inputs_for_coverage_output.append(k_inputs_for_coverage_time_prefix);
    inputs_for_coverage_output.append(std::to_string(core_execution_elapsed_ns));
    inputs_for_coverage_output.append(k_inputs_for_coverage_source_prefix);
    inputs_for_coverage_output.append(load_effective_input_source_name(source));
    inputs_for_coverage_output.append(k_inputs_for_coverage_count_prefix);
    inputs_for_coverage_output.append(std::to_string(new_global_covered_count));
    inputs_for_coverage_output.append(k_inputs_for_coverage_input_prefix);
    for (std::size_t parameter_index = 0; parameter_index < parameter_count; ++parameter_index) {
        if (parameter_index > 0) {
            inputs_for_coverage_output.push_back(',');
        }
        inputs_for_coverage_output.append(std::to_string(input_values[parameter_index]));
    }
    inputs_for_coverage_output.push_back(k_inputs_for_coverage_suffix);
}

void process_output_buffer::append_no_selectable_event(
    std::uint32_t process_id,
    std::uint64_t run_round_count
) {
    no_selectable_events_output.append(k_no_selectable_prefix);
    no_selectable_events_output.append(std::to_string(process_id));
    no_selectable_events_output.append(k_no_selectable_middle);
    no_selectable_events_output.append(std::to_string(run_round_count));
    no_selectable_events_output.push_back(k_no_selectable_suffix);
}

void process_output_buffer::append_to(
    std::string& merged_inputs_for_coverage_output,
    std::string& merged_no_selectable_events_output
) const {
    merged_inputs_for_coverage_output.append(inputs_for_coverage_output);
    merged_no_selectable_events_output.append(no_selectable_events_output);
}

void process_output_buffer::serialize_to_bytes(std::string& out_payload) const {
    out_payload.clear();
    out_payload.reserve(
        sizeof(std::uint64_t) * 3 +
        inputs_for_coverage_output.size() +
        no_selectable_events_output.size()
    );
    append_u64_bytes(
        out_payload,
        last_new_coverage_core_execution_elapsed_ns
    );
    append_u64_bytes(
        out_payload,
        static_cast<std::uint64_t>(inputs_for_coverage_output.size())
    );
    append_u64_bytes(
        out_payload,
        static_cast<std::uint64_t>(no_selectable_events_output.size())
    );
    out_payload.append(inputs_for_coverage_output);
    out_payload.append(no_selectable_events_output);
}

bool process_output_buffer::append_deserialized_payload(
    const char* payload,
    std::size_t payload_size,
    std::uint64_t& out_last_new_coverage_core_execution_elapsed_ns,
    std::string& merged_inputs_for_coverage_output,
    std::string& merged_no_selectable_events_output
) {
    const char* current = payload;
    std::size_t remaining_size = payload_size;
    std::uint64_t deserialized_last_new_coverage_core_execution_elapsed_ns = 0;
    std::uint64_t inputs_size = 0;
    std::uint64_t no_selectable_size = 0;
    if (!read_u64_bytes(
            current,
            remaining_size,
            deserialized_last_new_coverage_core_execution_elapsed_ns
        ) ||
        !read_u64_bytes(current, remaining_size, inputs_size) ||
        !read_u64_bytes(current, remaining_size, no_selectable_size)) {
        return false;
    }

    const std::uint64_t expected_body_size = inputs_size + no_selectable_size;
    if (remaining_size != expected_body_size) {
        return false;
    }

    merged_inputs_for_coverage_output.append(
        current,
        current + static_cast<std::size_t>(inputs_size)
    );
    current += static_cast<std::size_t>(inputs_size);
    merged_no_selectable_events_output.append(
        current,
        current + static_cast<std::size_t>(no_selectable_size)
    );
    out_last_new_coverage_core_execution_elapsed_ns =
        deserialized_last_new_coverage_core_execution_elapsed_ns;
    return true;
}
