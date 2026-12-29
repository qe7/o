#include "o/bureaucracy_sort.hpp"
#include "o/compiler_sort.hpp"
#include "o/consultant_sort.hpp"
#include "o/exception_sort.hpp"
#include "o/git_sort.hpp"
#include "o/inode_sort.hpp"
#include "o/linker_sort.hpp"
#include "o/mutually_assured_sort.hpp"
#include "o/oom_sort.hpp"
#include "o/printf_sort.hpp"
#include "o/segfault_sort.hpp"
#include "o/signal_sort.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using Nanoseconds = std::chrono::duration<double, std::nano>;
using SortFunction = void (*)(std::span<int>);

struct Contestant {
    std::string_view name;
    SortFunction sort;
};

constexpr std::size_t elementCount = 32;
constexpr int timedRunCount = 5;
constexpr int baselineRepetitions = 100'000;

constexpr std::array contestants{
    Contestant{"bureaucracy_sort", o::bureaucracy_sort},
    Contestant{"compiler_sort", o::compiler_sort},
    Contestant{"consultant_sort", o::consultant_sort},
    Contestant{"exception_sort", o::exception_sort},
    Contestant{"git_sort", o::git_sort},
    Contestant{"inode_sort", o::inode_sort},
    Contestant{"linker_sort", o::linker_sort},
    Contestant{"mutually_assured_sort", o::mutually_assured_sort},
    Contestant{"oom_sort", o::oom_sort},
    Contestant{"printf_sort", o::printf_sort},
    Contestant{"segfault_sort", o::segfault_sort},
    Contestant{"signal_sort", o::signal_sort},
};

std::vector<int> randomValues() {
    std::mt19937 generator{20261229};
    std::uniform_int_distribution<int> distribution{std::numeric_limits<int>::min(), std::numeric_limits<int>::max()};
    std::vector<int> values(elementCount);
    std::ranges::generate(values, [&] { return distribution(generator); });
    return values;
}

// One std::sort of this size is close to the clock's resolution, so the baseline is averaged over many.
Nanoseconds measureStandardSort(const std::vector<int>& unsorted) {
    std::vector<int> values = unsorted;
    volatile int observedElement = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int repetition = 0; repetition < baselineRepetitions; ++repetition) {
        std::ranges::copy(unsorted, values.begin());
        std::ranges::sort(values);
        observedElement = values.front();
    }
    static_cast<void>(observedElement);
    return Nanoseconds{std::chrono::steady_clock::now() - start} / baselineRepetitions;
}

Nanoseconds measureMedian(const Contestant& contestant, const std::vector<int>& unsorted) {
    std::array<Nanoseconds, timedRunCount> durations;
    for (Nanoseconds& duration : durations) {
        std::vector<int> values = unsorted;
        const auto start = std::chrono::steady_clock::now();
        contestant.sort(values);
        duration = std::chrono::steady_clock::now() - start;
        if (!std::ranges::is_sorted(values)) {
            throw std::runtime_error("produced an unsorted array, which is against the rules");
        }
    }
    std::ranges::sort(durations);
    return durations[timedRunCount / 2];
}

void printRow(std::string_view name, Nanoseconds duration, Nanoseconds baseline) {
    std::cout << std::format("| `{}` | {:.3f} | {:.0f}x |\n", name, duration.count() / 1000.0, duration / baseline)
              << std::flush;
}

}

int main() {
    const std::vector<int> unsorted = randomValues();
    const Nanoseconds baseline = measureStandardSort(unsorted);
    bool hasFailure = false;

    std::cout << std::format("{} random ints, median of {} runs\n\n", elementCount, timedRunCount)
              << "| Algorithm | Microseconds | Relative to `std::sort` |\n|---|---:|---:|\n";
    printRow("std::sort", baseline, baseline);
    for (const Contestant& contestant : contestants) {
        try {
            printRow(contestant.name, measureMedian(contestant, unsorted), baseline);
        } catch (const std::exception& failure) {
            hasFailure = true;
            std::cout << std::format("| `{}` | withdrew | {} |\n", contestant.name, failure.what());
        }
    }
    return hasFailure ? EXIT_FAILURE : EXIT_SUCCESS;
}
