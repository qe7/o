#include ALGORITHM_HEADER

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <string_view>
#include <vector>

#define CONCATENATE_EXPANDED(left, right) left##right
#define CONCATENATE(left, right) CONCATENATE_EXPANDED(left, right)
#define STRINGIFY_EXPANDED(text) #text
#define STRINGIFY(text) STRINGIFY_EXPANDED(text)

namespace {

constexpr std::size_t comfortableSize = o::CONCATENATE(ALGORITHM, _comfortable_size);
static_assert(comfortableSize >= 8, "Even these algorithms have to manage eight elements.");

int failureCount = 0;

void expectSorted(std::string_view scenario, std::vector<int> values) {
    std::vector<int> expected = values;
    std::ranges::sort(expected);
    o::ALGORITHM(std::span<int>{values});
    const bool isCorrect = values == expected;
    std::cout << (isCorrect ? "  ok    " : "  WRONG ") << scenario << std::endl;
    if (!isCorrect) {
        ++failureCount;
    }
}

std::vector<int> randomValues(std::size_t count, int smallest, int largest) {
    static std::mt19937 generator{20261229};
    std::uniform_int_distribution<int> distribution{smallest, largest};
    std::vector<int> values(count);
    std::ranges::generate(values, [&] { return distribution(generator); });
    return values;
}

}

int main() {
    constexpr int smallestInt = std::numeric_limits<int>::min();
    constexpr int largestInt = std::numeric_limits<int>::max();

    std::cout << STRINGIFY(ALGORITHM) << std::endl;
    expectSorted("nothing", {});
    expectSorted("one element", {42});
    expectSorted("two elements, wrong way round", {2, 1});
    expectSorted("all the same", std::vector<int>(8, 7));
    expectSorted("negatives and zero", {0, -1, 5, -30, 12, -1, 0});
    expectSorted("the extremes of int", {largestInt, 0, smallestInt, -1, largestInt, 1, smallestInt});

    std::vector<int> ascending(comfortableSize);
    std::iota(ascending.begin(), ascending.end(), -3);
    expectSorted("already sorted", ascending);
    std::ranges::reverse(ascending);
    expectSorted("reversed", ascending);

    expectSorted("many duplicates", randomValues(comfortableSize, -3, 3));
    expectSorted("random across all of int", randomValues(comfortableSize, smallestInt, largestInt));
    expectSorted("random again, to catch leftover state", randomValues(comfortableSize, smallestInt, largestInt));

    return failureCount == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
