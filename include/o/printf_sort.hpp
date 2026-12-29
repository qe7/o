#pragma once

#include <array>
#include <bit>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdio>
#include <span>
#include <string_view>
#include <system_error>

namespace o {

inline constexpr std::size_t printf_sort_comfortable_size = 2000;

namespace printf_sort_details {

static_assert(sizeof(int) == 4 && CHAR_BIT == 8, "The format strings are written for four-byte integers.");

using IntegerBytes = std::array<unsigned char, sizeof(int)>;
using SortableText = std::array<char, 2 * sizeof(int) + 1>;

inline void requireSuccess(int printedCharacterCount) {
    if (printedCharacterCount < 0) {
        throw std::system_error(errno, std::generic_category(), "printf_sort: the integers could not be printed");
    }
}

inline SortableText formatForComparison(int value) {
    // Flipping the sign bit makes the alphabetical order of the hexadecimal digits equal to the order of the ints.
    constexpr unsigned int signBit = 0x80000000U;
    SortableText text;
    requireSuccess(std::snprintf(text.data(), text.size(), "%08x", static_cast<unsigned int>(value) ^ signBit));
    return text;
}

inline bool isPrintedBefore(int left, int right) {
    const SortableText leftText = formatForComparison(left);
    const SortableText rightText = formatForComparison(right);
    return std::string_view{leftText.data()} < std::string_view{rightText.data()};
}

// %hhn stores the low byte of the number of characters printed so far, which only ever grows, so moving from
// one byte to a smaller one means printing onwards until the count wraps round.
inline int paddingBetween(unsigned char bytePrintedBefore, unsigned char byteWanted) {
    return static_cast<unsigned char>(byteWanted - bytePrintedBefore);
}

// The paddings are arguments, so they are all computed before printf overwrites either value.
inline void swapByPrinting(int& left, int& right) {
    const IntegerBytes newLeft = std::bit_cast<IntegerBytes>(right);
    const IntegerBytes newRight = std::bit_cast<IntegerBytes>(left);
    auto* const leftBytes = reinterpret_cast<signed char*>(&left);
    auto* const rightBytes = reinterpret_cast<signed char*>(&right);

    requireSuccess(std::snprintf(
        nullptr, 0,
        "%*s%hhn%*s%hhn%*s%hhn%*s%hhn"
        "%*s%hhn%*s%hhn%*s%hhn%*s%hhn",
        paddingBetween(0, newLeft[0]), "", &leftBytes[0],
        paddingBetween(newLeft[0], newLeft[1]), "", &leftBytes[1],
        paddingBetween(newLeft[1], newLeft[2]), "", &leftBytes[2],
        paddingBetween(newLeft[2], newLeft[3]), "", &leftBytes[3],
        paddingBetween(newLeft[3], newRight[0]), "", &rightBytes[0],
        paddingBetween(newRight[0], newRight[1]), "", &rightBytes[1],
        paddingBetween(newRight[1], newRight[2]), "", &rightBytes[2],
        paddingBetween(newRight[2], newRight[3]), "", &rightBytes[3]));
}

}

inline void printf_sort(std::span<int> values) {
    using namespace printf_sort_details;

    for (std::size_t destination = 0; destination < values.size(); ++destination) {
        std::size_t smallest = destination;
        for (std::size_t candidate = destination + 1; candidate < values.size(); ++candidate) {
            if (isPrintedBefore(values[candidate], values[smallest])) {
                smallest = candidate;
            }
        }
        if (smallest != destination) {
            swapByPrinting(values[destination], values[smallest]);
        }
    }
}

}
