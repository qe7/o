#pragma once

#include <array>
#include <cstddef>
#include <exception>
#include <span>
#include <utility>

namespace o {

inline constexpr std::size_t exception_sort_comfortable_size = 4096;

namespace exception_sort_details {

// One severity per base-four digit. A thrown digit is caught by the first clause at least as
// severe as itself, so the clauses must run from the most derived class to the base.
struct Fatal {
    int value;
};
struct Serious : Fatal {};
struct Minor : Serious {};
struct Negligible : Minor {};

inline constexpr unsigned severityCount = 4;
inline constexpr unsigned bitsPerSeverity = 2;
inline constexpr unsigned bitsPerValue = 32;
static_assert(sizeof(int) * 8 == bitsPerValue);

// Polymorphic because std::rethrow_if_nested finds the nested exception with dynamic_cast.
struct Burden {
    explicit Burden(int burdenValue) : value{burdenValue} {}
    Burden(const Burden&) = default;
    Burden& operator=(const Burden&) = default;
    virtual ~Burden() = default;

    int value;
};

struct RockBottom {};

// A stack of ints in which each exception was thrown while handling the one beneath it.
class Pile {
public:
    void bury(int value) {
        try {
            try {
                std::rethrow_exception(top);
            } catch (...) {
                std::throw_with_nested(Burden{value});
            }
        } catch (const Burden&) {
            top = std::current_exception();
        }
    }

    template <typename Listener>
    void confessEverything(Listener listener) {
        try {
            while (true) {
                listener(confess());
            }
        } catch (const RockBottom&) {
        }
    }

private:
    // Releases one exception at a time: dropping a whole pile at once would destroy it
    // recursively and use stack in proportion to its height.
    int confess() {
        try {
            std::rethrow_exception(top);
        } catch (const Burden& burden) {
            try {
                std::rethrow_if_nested(burden);
            } catch (...) {
                top = std::current_exception();
            }
            return burden.value;
        }
    }

    std::exception_ptr top = std::make_exception_ptr(RockBottom{});
};

template <typename Severity>
[[noreturn]] void complain(int value) {
    Severity complaint;
    complaint.value = value;
    throw complaint;
}

[[noreturn]] inline void complainAboutDigit(int value, unsigned lowestBit) {
    static constexpr std::array<void (*)(int), severityCount> complaints{
        complain<Negligible>, complain<Minor>, complain<Serious>, complain<Fatal>};
    constexpr unsigned signBit = 1U << (bitsPerValue - 1);
    const unsigned orderedBits = static_cast<unsigned>(value) ^ signBit;
    complaints[(orderedBits >> lowestBit) % severityCount](value);
    std::unreachable();
}

inline void triage(int value, unsigned lowestBit, std::array<Pile, severityCount>& piles) {
    try {
        complainAboutDigit(value, lowestBit);
    } catch (const Negligible& complaint) {
        piles[0].bury(complaint.value);
    } catch (const Minor& complaint) {
        piles[1].bury(complaint.value);
    } catch (const Serious& complaint) {
        piles[2].bury(complaint.value);
    } catch (const Fatal& complaint) {
        piles[3].bury(complaint.value);
    }
}

}

inline void exception_sort(std::span<int> values) {
    using namespace exception_sort_details;

    Pile everything;
    for (const int value : values) {
        everything.bury(value);
    }

    for (unsigned lowestBit = 0; lowestBit < bitsPerValue; lowestBit += bitsPerSeverity) {
        std::array<Pile, severityCount> piles;
        everything.confessEverything([&](int value) { triage(value, lowestBit, piles); });

        // Triage reversed the order within each pile. Gathering from the most severe pile down
        // reverses it back, which keeps the pass stable and leaves the smallest digit on top.
        for (std::size_t severity = severityCount; severity-- > 0;) {
            piles[severity].confessEverything([&](int value) { everything.bury(value); });
        }
    }

    auto destination = values.begin();
    everything.confessEverything([&](int value) { *destination++ = value; });
}

}
