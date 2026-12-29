#pragma once

#include "o/toolchain.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

namespace o {

inline constexpr std::size_t linker_sort_comfortable_size = 8192;

namespace linker_sort_details {

inline constexpr std::string_view sortingLinkerScript = R"(SECTIONS
{
    .sorted 0 : { *(SORT_BY_NAME(.element.*)) }
    /DISCARD/ : { *(*) }
}
)";

inline std::uint32_t orderPreservingKey(int value) {
    static_assert(sizeof(int) == sizeof(std::uint32_t));
    constexpr std::uint32_t signBit = 0x8000'0000;
    return static_cast<std::uint32_t>(value) ^ signBit;
}

inline std::string writeAssembly(std::span<const int> values) {
    std::string assembly;
    std::size_t uniqueId = 0;
    for (const int value : values) {
        // Without a unique id the assembler would fold equal elements into one shared section.
        std::format_to(std::back_inserter(assembly), ".section .element.{:08x},\"a\",%progbits,unique,{}\n.4byte {}\n",
                       orderPreservingKey(value), uniqueId, value);
        ++uniqueId;
    }
    return assembly;
}

}

inline void linker_sort(std::span<int> values) {
    using namespace linker_sort_details;
    using namespace toolchain_details;
    if (values.empty()) {
        return;
    }
    const TemporaryDirectory workspace;
    const std::filesystem::path assemblyPath = workspace / "elements.s";
    const std::filesystem::path objectPath = workspace / "elements.o";
    const std::filesystem::path scriptPath = workspace / "sort.ld";
    const std::filesystem::path sortedPath = workspace / "sorted";

    writeFile(assemblyPath, writeAssembly(values));
    writeFile(scriptPath, sortingLinkerScript);
    runFirstInstalledTool({"as"}, {assemblyPath.string(), "-o", objectPath.string()}, workspace);
    // Other linkers installed as ld may not support binary output, so GNU ld is requested by its own name first.
    runFirstInstalledTool({"ld.bfd", "ld"},
                          {"--oformat=binary", "--entry=0", "-T", scriptPath.string(), objectPath.string(), "-o",
                           sortedPath.string()},
                          workspace);
    readSortedImage(sortedPath, values);
}

}
