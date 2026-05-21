#pragma once

#include <chrono>
#include <cstdint>

using steady_clock_type = std::chrono::steady_clock;

inline std::uint64_t steady_clock_time_point_ns(
    const steady_clock_type::time_point& time_point
) {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            time_point.time_since_epoch()
        ).count()
    );
}

inline std::uint64_t steady_clock_now_ns() {
    return steady_clock_time_point_ns(steady_clock_type::now());
}

inline std::uint64_t steady_clock_elapsed_ns(
    const steady_clock_type::time_point& begin_time,
    const steady_clock_type::time_point& end_time
) {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            end_time - begin_time
        ).count()
    );
}
