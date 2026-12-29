#pragma once

#include "o/toolchain.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace o {

inline constexpr std::size_t compiler_sort_comfortable_size = 256;

namespace compiler_sort_details {

inline constexpr std::string_view typeLevelMergeSort = R"cpp(#include <cstdio>

template <int...> struct Run {};
template <typename...> struct Runs {};

template <typename Merged, typename Left, typename Right> struct Merge;
template <bool IsLeftNext, typename Merged, typename Left, typename Right> struct MergeNext;

template <int... Merged, int Left, int... LeftRest, int Right, int... RightRest>
struct Merge<Run<Merged...>, Run<Left, LeftRest...>, Run<Right, RightRest...>>
    : MergeNext<(Left <= Right), Run<Merged...>, Run<Left, LeftRest...>, Run<Right, RightRest...>> {};

template <int... Merged, int... LeftRest>
struct Merge<Run<Merged...>, Run<LeftRest...>, Run<>> {
    using Result = Run<Merged..., LeftRest...>;
};

template <int... Merged, int Right, int... RightRest>
struct Merge<Run<Merged...>, Run<>, Run<Right, RightRest...>> {
    using Result = Run<Merged..., Right, RightRest...>;
};

template <int... Merged, int Left, int... LeftRest, typename Right>
struct MergeNext<true, Run<Merged...>, Run<Left, LeftRest...>, Right>
    : Merge<Run<Merged..., Left>, Run<LeftRest...>, Right> {};

template <int... Merged, typename Left, int Right, int... RightRest>
struct MergeNext<false, Run<Merged...>, Left, Run<Right, RightRest...>>
    : Merge<Run<Merged..., Right>, Left, Run<RightRest...>> {};

template <typename ThisRound, typename NextRound> struct Sort;

template <typename First, typename Second, typename... Rest, typename... Next>
struct Sort<Runs<First, Second, Rest...>, Runs<Next...>>
    : Sort<Runs<Rest...>, Runs<Next..., typename Merge<Run<>, First, Second>::Result>> {};

template <typename Unpaired, typename First, typename... Next>
struct Sort<Runs<Unpaired>, Runs<First, Next...>> : Sort<Runs<First, Next..., Unpaired>, Runs<>> {};

template <typename First, typename... Next>
struct Sort<Runs<>, Runs<First, Next...>> : Sort<Runs<First, Next...>, Runs<>> {};

template <typename Sorted>
struct Sort<Runs<Sorted>, Runs<>> {
    using Result = Sorted;
};

template <int... Values>
bool print(Run<Values...>) {
    static constexpr int values[] = {Values...};
    return std::fwrite(values, sizeof values, 1, stdout) == 1 && std::fflush(stdout) == 0;
}

)cpp";

inline std::string integerLiteral(int value) {
    // C++ has no negative literals: -2147483648 is a negated long.
    if (value == std::numeric_limits<int>::min()) {
        return "(" + std::to_string(value + 1) + " - 1)";
    }
    return std::to_string(value);
}

inline std::string writeProgram(std::span<const int> values) {
    std::string program{typeLevelMergeSort};
    program += "using Unsorted = Runs<";
    std::string_view separator = "\n    ";
    for (const int value : values) {
        program += separator;
        program += "Run<" + integerLiteral(value) + ">";
        separator = ",\n    ";
    }
    program += ">;\n\nint main() {\n    return print(Sort<Unsorted, Runs<>>::Result{}) ? 0 : 1;\n}\n";
    return program;
}

inline std::size_t templateDepth(std::size_t elementCount) {
    // The rounds nest about one instantiation per element, and the last merge adds two more per element.
    constexpr std::size_t depthPerElement = 4;
    constexpr std::size_t fixedDepth = 128;
    return depthPerElement * elementCount + fixedDepth;
}

}

inline void compiler_sort(std::span<int> values) {
    using namespace compiler_sort_details;
    using namespace toolchain_details;
    if (values.empty()) {
        return;
    }
    const TemporaryDirectory workspace;
    const std::filesystem::path sourcePath = workspace / "sort.cpp";
    const std::filesystem::path programPath = workspace / "sort";
    const std::filesystem::path sortedPath = workspace / "sorted";

    writeFile(sourcePath, writeProgram(values));
    runFirstInstalledTool({"g++", "c++", "clang++"},
                          {"-std=c++17", "-O0", "-ftemplate-depth=" + std::to_string(templateDepth(values.size())),
                           sourcePath.string(), "-o", programPath.string()},
                          workspace);
    if (const std::error_code startError = runTool({programPath.string()}, workspace, sortedPath)) {
        throw std::system_error(startError, "The array compiled but was not permitted to run");
    }
    readSortedImage(sortedPath, values);
}

}
