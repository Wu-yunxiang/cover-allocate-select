#pragma once

#include <exception>

struct process_deadline_exceeded_error final : public std::exception {
    const char* what() const noexcept override {
        return "process deadline exceeded";
    }
};
