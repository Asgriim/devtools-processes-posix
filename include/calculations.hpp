#pragma once

#include "geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <sys/types.h>
#include <unordered_map>

struct CalculationResult {
    double milliseconds_;
    double area_;
};

class Calculations
{
public:
    Calculations()                               = default;
    Calculations(const Calculations&)            = delete;
    Calculations& operator=(const Calculations&) = delete;
    ~Calculations();

    void start(const std::string& name, const std::vector<Circle>& circles, std::uint64_t tries, std::size_t thread_count, std::uint64_t seed);
    std::optional<CalculationResult> result(const std::string& name, bool wait);
    void waitForInput();
    void waitAll();

private:
    struct Calculation {
        pid_t pid_   = -1;
        int read_fd_ = -1;
        std::optional<CalculationResult> result_;
    };

    bool pollEvents(bool watch_input, int timeout);
    static void collect(Calculation& calculation);
    void launch(Calculation& calculation, const std::vector<Circle>& circles, std::uint64_t tries, std::size_t thread_count, std::uint64_t seed);
    std::unordered_map<std::string, Calculation> calculations_;
    std::vector<Calculation*> active_;
};
