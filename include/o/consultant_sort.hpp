#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace o {

inline constexpr std::size_t consultant_sort_comfortable_size = 1'000'000;

enum class ConsultantRecommendation : std::uint8_t {
    AcquireSomeElements,
    StayTheCourseUnderSupervision,
    PhasedRealignment,
    RootAndBranchTransformation,
    StrategicReversal,
};

constexpr std::string_view describeRecommendation(ConsultantRecommendation recommendation) {
    switch (recommendation) {
        case ConsultantRecommendation::AcquireSomeElements:
            return "acquire some elements, then call us";
        case ConsultantRecommendation::StayTheCourseUnderSupervision:
            return "change nothing, under supervision";
        case ConsultantRecommendation::PhasedRealignment:
            return "a phased realignment, delivered in one phase";
        case ConsultantRecommendation::RootAndBranchTransformation:
            return "root-and-branch transformation of a list of integers";
        case ConsultantRecommendation::StrategicReversal:
            return "a strategic reversal, the client having been entirely right in the wrong direction";
    }
    std::unreachable();
}

struct EngagementFindings {
    std::uint64_t elementCount = 0;
    std::uint64_t elementsAlreadyInPlace = 0;
    std::uint64_t elementsMoved = 0;
    std::uint64_t inversionCount = 0;
    std::uint64_t pairCount = 0;
    std::uint64_t longestOrderedRun = 0;
};

struct InvoiceLine {
    std::string_view description;
    std::uint64_t quantity = 0;
    std::uint64_t unitPriceCents = 0;
    std::uint64_t amountCents = 0;
};

struct EngagementDeliverable {
    EngagementFindings findings;
    ConsultantRecommendation recommendation{};
    std::string executiveSummary;
    std::array<InvoiceLine, 7> invoiceLines;
    std::uint64_t totalCents = 0;
};

namespace consultant_sort_details {

inline constexpr std::uint64_t discoveryWorkshopCents = 480'000;
inline constexpr std::uint64_t stakeholderAlignmentCents = 8'500;
inline constexpr std::uint64_t standardSortLicenceCents = 1'250'000;
inline constexpr std::uint64_t changeRequestCents = 14'000;
inline constexpr std::uint64_t reassuranceCents = 600'000;
inline constexpr std::uint64_t executiveSummaryCents = 95'000;
inline constexpr std::uint64_t expensesCents = 31'240;

inline std::uint64_t addBillably(std::uint64_t left, std::uint64_t right) {
    std::uint64_t sum;
    if (__builtin_add_overflow(left, right, &sum)) {
        throw std::overflow_error("consultant_sort: the engagement has outgrown 64-bit accounting");
    }
    return sum;
}

inline std::uint64_t multiplyBillably(std::uint64_t left, std::uint64_t right) {
    std::uint64_t product;
    if (__builtin_mul_overflow(left, right, &product)) {
        throw std::overflow_error("consultant_sort: the engagement has outgrown 64-bit accounting");
    }
    return product;
}

inline std::uint64_t countPairs(std::uint64_t elementCount) {
    if (elementCount < 2) {
        return 0;
    }
    return elementCount % 2 == 0 ? multiplyBillably(elementCount / 2, elementCount - 1)
                                 : multiplyBillably(elementCount, (elementCount - 1) / 2);
}

struct DueDiligence {
    std::vector<int> projectedOutcome;
    std::uint64_t inversionCount = 0;
};

// Counting inversions is a merge sort, so the array is already sorted here, in an appendix nobody opens.
// The total cannot overflow: it never exceeds countPairs, which has been checked by then.
inline DueDiligence performDueDiligence(std::span<const int> values) {
    std::vector<int> source(values.begin(), values.end());
    std::vector<int> destination(values.size());
    std::uint64_t inversionCount = 0;
    for (std::size_t runLength = 1; runLength < source.size(); runLength *= 2) {
        for (std::size_t begin = 0; begin < source.size(); begin += 2 * runLength) {
            const std::size_t middle = std::min(begin + runLength, source.size());
            const std::size_t end = std::min(middle + runLength, source.size());
            std::size_t left = begin;
            std::size_t right = middle;
            for (std::size_t output = begin; output < end; ++output) {
                const bool takesLeft = right == end || (left < middle && source[left] <= source[right]);
                if (takesLeft) {
                    destination[output] = source[left++];
                } else {
                    inversionCount += middle - left;
                    destination[output] = source[right++];
                }
            }
        }
        source.swap(destination);
    }
    return {std::move(source), inversionCount};
}

inline std::uint64_t measureLongestOrderedRun(std::span<const int> values) {
    std::uint64_t longestRun = 0;
    std::uint64_t currentRun = 0;
    for (std::size_t index = 0; index < values.size(); ++index) {
        const bool continuesRun = index > 0 && values[index - 1] <= values[index];
        currentRun = continuesRun ? currentRun + 1 : 1;
        longestRun = std::max(longestRun, currentRun);
    }
    return longestRun;
}

inline EngagementFindings assessClient(std::span<const int> values) {
    EngagementFindings findings;
    findings.elementCount = values.size();
    findings.pairCount = countPairs(values.size());
    findings.longestOrderedRun = measureLongestOrderedRun(values);
    const DueDiligence dueDiligence = performDueDiligence(values);
    findings.inversionCount = dueDiligence.inversionCount;
    for (std::size_t index = 0; index < values.size(); ++index) {
        findings.elementsAlreadyInPlace += values[index] == dueDiligence.projectedOutcome[index];
    }
    findings.elementsMoved = findings.elementCount - findings.elementsAlreadyInPlace;
    return findings;
}

inline ConsultantRecommendation recommend(const EngagementFindings& findings) {
    if (findings.elementCount == 0) {
        return ConsultantRecommendation::AcquireSomeElements;
    }
    if (findings.inversionCount == 0) {
        return ConsultantRecommendation::StayTheCourseUnderSupervision;
    }
    if (findings.inversionCount == findings.pairCount) {
        return ConsultantRecommendation::StrategicReversal;
    }
    const bool isMostlyInOrder = findings.inversionCount < findings.pairCount / 4;
    return isMostlyInOrder ? ConsultantRecommendation::PhasedRealignment
                           : ConsultantRecommendation::RootAndBranchTransformation;
}

inline std::string groupThousands(std::uint64_t number) {
    std::string digits = std::to_string(number);
    for (std::size_t position = digits.size(); position > 3;) {
        position -= 3;
        digits.insert(position, 1, ',');
    }
    return digits;
}

inline std::string formatMoney(std::uint64_t cents) {
    return std::format("{}.{:02}", groupThousands(cents / 100), cents % 100);
}

inline std::string writeExecutiveSummary(const EngagementFindings& findings,
                                         ConsultantRecommendation recommendation) {
    if (findings.elementCount == 0) {
        return std::format("We interviewed all 0 stakeholders and found them aligned. Our recommendation: {}.",
                           describeRecommendation(recommendation));
    }
    const double disorderPercent =
        findings.pairCount == 0
            ? 0.0
            : 100.0 * static_cast<double>(findings.inversionCount) / static_cast<double>(findings.pairCount);
    return std::format(
        "Elements consulted: {}. Already where they needed to be, and told so at the standard rate: {}. "
        "Pairs in the wrong order: {} of {} ({:.1f}%). "
        "Longest run already in order, hereafter the core competency: {}. "
        "Our recommendation: {}.",
        groupThousands(findings.elementCount), groupThousands(findings.elementsAlreadyInPlace),
        groupThousands(findings.inversionCount), groupThousands(findings.pairCount), disorderPercent,
        groupThousands(findings.longestOrderedRun), describeRecommendation(recommendation));
}

inline InvoiceLine bill(std::string_view description, std::uint64_t quantity, std::uint64_t unitPriceCents) {
    return {description, quantity, unitPriceCents, multiplyBillably(quantity, unitPriceCents)};
}

inline void raiseInvoice(EngagementDeliverable& deliverable) {
    const EngagementFindings& findings = deliverable.findings;
    const std::uint64_t reassurancesRequired = findings.elementsMoved == 0 ? 1 : 0;
    deliverable.invoiceLines = {
        bill("Discovery workshop (what is a list, and who owns it)", 1, discoveryWorkshopCents),
        bill("Stakeholder alignment, one-to-one, per element", findings.elementCount, stakeholderAlignmentCents),
        bill("Licence for std::sort (already installed at client site)", 1, standardSortLicenceCents),
        bill("Change request, per element moved", findings.elementsMoved, changeRequestCents),
        bill("Written reassurance that nothing needed moving", reassurancesRequired, reassuranceCents),
        bill("Executive summary of this invoice", 1, executiveSummaryCents),
        bill("Expenses (rail, one sandwich, a second sandwich)", 1, expensesCents),
    };
    for (const InvoiceLine& line : deliverable.invoiceLines) {
        deliverable.totalCents = addBillably(deliverable.totalCents, line.amountCents);
    }
}

}

// Sorts the values and returns the deliverable. If this throws, the values are untouched and nothing is owed.
inline EngagementDeliverable engageConsultants(std::span<int> values) {
    using namespace consultant_sort_details;
    EngagementDeliverable deliverable;
    deliverable.findings = assessClient(values);
    deliverable.recommendation = recommend(deliverable.findings);
    deliverable.executiveSummary = writeExecutiveSummary(deliverable.findings, deliverable.recommendation);
    raiseInvoice(deliverable);
    std::sort(values.begin(), values.end());
    return deliverable;
}

inline std::string renderDeliverable(const EngagementDeliverable& deliverable) {
    using namespace consultant_sort_details;
    std::string text =
        std::format("EXECUTIVE SUMMARY\n{}\n\nINVOICE\n{:<58}{:>12}{:>14}{:>18}\n", deliverable.executiveSummary,
                    "Item", "Quantity", "Unit price", "Amount");
    for (const InvoiceLine& line : deliverable.invoiceLines) {
        if (line.quantity > 0) {
            text += std::format("{:<58}{:>12}{:>14}{:>18}\n", line.description, groupThousands(line.quantity),
                                formatMoney(line.unitPriceCents), formatMoney(line.amountCents));
        }
    }
    text += std::format("{:<84}{:>18}\n\nPayment is due before the array is next modified.\n", "Total due",
                        formatMoney(deliverable.totalCents));
    return text;
}

// The invoice is still raised in full; the caller has merely chosen not to open it.
inline void consultant_sort(std::span<int> values) {
    engageConsultants(values);
}

}
