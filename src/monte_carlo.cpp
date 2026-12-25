#include "monte_carlo.hpp"

#include <functional>
#include <future>
#include <random>

static std::uint64_t countHits(const std::vector<Circle>& circles, Rectangle bounds, std::uint64_t tries, std::uint64_t seed)
{
    std::mt19937_64 generator(seed);
    std::uniform_real_distribution<double> sample_x(bounds.left_, bounds.right_);
    std::uniform_real_distribution<double> sample_y(bounds.bottom_, bounds.top_);
    std::uint64_t hits = 0;

    for (std::uint64_t i = 0; i < tries; ++i) {
        const double x = sample_x(generator);
        const double y = sample_y(generator);

        for (const auto& circle : circles) {
            if (containsPoint(circle, x, y)) {
                ++hits;
                break;
            }
        }
    }

    return hits;
}

double
estimateArea(const std::vector<Circle>& circles, std::uint64_t tries, std::size_t thread_count, std::uint64_t seed, const std::function<void()>& on_ready)
{
    const auto bounds     = boundingBox(circles);
    const auto per_thread = tries / thread_count;
    const auto remainder  = tries % thread_count;
    std::vector<std::future<std::uint64_t>> results;
    results.reserve(thread_count);

    std::promise<bool> start;
    const auto ready = start.get_future().share();

    try {
        for (std::size_t i = 0; i < thread_count; ++i) {
            auto count = per_thread;

            if (i < remainder) {
                ++count;
            }

            results.push_back(std::async(std::launch::async, [ready, &circles, bounds, count, seed, i] {
                if (!ready.get()) {
                    return std::uint64_t{0};
                }

                return countHits(circles, bounds, count, seed + i);
            }));
        }

        on_ready();
    } catch (...) {
        start.set_value(false);
        throw;
    }

    start.set_value(true);
    std::uint64_t total_hits = 0;

    for (auto& result : results) {
        total_hits += result.get();
    }

    const double width  = bounds.right_ - bounds.left_;
    const double height = bounds.top_ - bounds.bottom_;
    return width * height * total_hits / tries;
}
