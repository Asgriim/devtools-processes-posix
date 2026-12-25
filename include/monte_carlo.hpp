#pragma once

#include "geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>

double
estimateArea(const std::vector<Circle>& circles, std::uint64_t tries, std::size_t thread_count, std::uint64_t seed, const std::function<void()>& on_ready);
