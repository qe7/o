#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace o {

inline constexpr std::size_t bureaucracy_sort_comfortable_size = 5'000;

inline constexpr std::string_view transpositionFormTitle =
    "Form 27-B stroke 11 (Application for the Transposition of Two Adjacent Elements, Not for Use by Triplets)";

enum class ProceduralGrievance : std::uint8_t {
    InkIsTheWrongBlue,
    AnnexCIsMissing,
    StapleIsInTheAdvisoryCorner,
    DateIsInTheFuturePerfect,
};

inline constexpr std::size_t proceduralGrievanceCount = 4;

constexpr std::string_view describeGrievance(ProceduralGrievance grievance) {
    switch (grievance) {
        case ProceduralGrievance::InkIsTheWrongBlue:
            return "completed in blue ink, but not the blue";
        case ProceduralGrievance::AnnexCIsMissing:
            return "Annex C (Declaration That Annexes A and B Do Not Exist) not enclosed";
        case ProceduralGrievance::StapleIsInTheAdvisoryCorner:
            return "stapled in the corner reserved for advice";
        case ProceduralGrievance::DateIsInTheFuturePerfect:
            return "dated by when it will have been received";
    }
    std::unreachable();
}

struct BureaucracyReport {
    std::uint64_t inspectionsConducted = 0;
    std::uint64_t formsFiled = 0;
    std::uint64_t submissionsReceived = 0;
    std::array<std::uint64_t, proceduralGrievanceCount> rejectionsByGrievance{};
    std::uint64_t signaturesCollected = 0;
    std::uint64_t signaturesVoidedByRejection = 0;
    std::uint64_t referralsToDeputy = 0;
    std::uint64_t signaturesByExternalContractors = 0;
    std::uint64_t swapsAuthorised = 0;
    std::uint64_t businessDaysElapsed = 0;

    std::uint64_t rejectionsIssued() const {
        return std::accumulate(rejectionsByGrievance.begin(), rejectionsByGrievance.end(), std::uint64_t{0});
    }
};

namespace bureaucracy_sort_details {

inline constexpr std::size_t signaturesRequired = 3;
inline constexpr std::size_t appointeesPerForm = signaturesRequired + 1;
inline constexpr std::size_t deputySeat = signaturesRequired;

inline constexpr std::uint64_t businessDaysPerInspection = 1;
inline constexpr std::uint64_t businessDaysInTheInTray = 3;
inline constexpr std::uint64_t businessDaysPerSignature = 1;
inline constexpr std::uint64_t businessDaysToDiscoverSomeoneIsOnLeave = 5;
inline constexpr std::uint64_t businessDaysPerRejectionLetter = 10;
inline constexpr std::uint64_t businessDaysToMoveTheElements = 1;
inline constexpr std::uint64_t businessDaysPerYear = 260;

struct Appointee {
    std::optional<ProceduralGrievance> grievance;
    bool isExternalContractor;
};

using Appointees = std::array<Appointee, appointeesPerForm>;

// Contractors have not completed the induction, which is where Annex C is explained.
inline constexpr Appointee externalContractor{ProceduralGrievance::AnnexCIsMissing, true};

constexpr Appointee appointElement(int value) {
    const std::size_t temperament = static_cast<unsigned int>(value) % (proceduralGrievanceCount + 1);
    if (temperament == proceduralGrievanceCount) {
        return {std::nullopt, false};
    }
    return {static_cast<ProceduralGrievance>(temperament), false};
}

class TranspositionForm {
public:
    TranspositionForm(std::uint64_t serialNumber, std::size_t leftPosition)
        : serialNumber{serialNumber}, leftPosition{leftPosition} {}

    bool satisfies(const Appointee& appointee) const {
        return !appointee.grievance || isRemedied[std::to_underlying(*appointee.grievance)];
    }

    void remedy(ProceduralGrievance grievance) { isRemedied[std::to_underlying(grievance)] = true; }

    const std::uint64_t serialNumber;
    const std::size_t leftPosition;

private:
    std::array<bool, proceduralGrievanceCount> isRemedied{};
};

// Only the Secretariat can issue one, and carrying out the swap consumes it.
class SwapAuthorisation {
public:
    SwapAuthorisation(SwapAuthorisation&&) = default;
    SwapAuthorisation(const SwapAuthorisation&) = delete;

private:
    friend class Secretariat;
    explicit SwapAuthorisation(std::size_t leftPosition) : leftPosition{leftPosition} {}
    std::size_t leftPosition;
};

class Secretariat {
public:
    explicit Secretariat(std::span<int> values) : values{values} {}

    BureaucracyReport processAllElements() {
        std::size_t unsettledCount = values.size();
        while (unsettledCount > 1) {
            unsettledCount = conductInspection(unsettledCount);
        }
        return report;
    }

private:
    // Returns how many leading elements may still be out of order; everything beyond the last swap is settled.
    std::size_t conductInspection(std::size_t unsettledCount) {
        ++report.inspectionsConducted;
        report.businessDaysElapsed += businessDaysPerInspection;
        std::size_t stillUnsettledCount = 0;
        for (std::size_t rightPosition = 1; rightPosition < unsettledCount; ++rightPosition) {
            const std::size_t leftPosition = rightPosition - 1;
            if (values[leftPosition] > values[rightPosition]) {
                carryOut(obtainAuthorisation(leftPosition));
                stillUnsettledCount = rightPosition;
            }
        }
        return stillUnsettledCount;
    }

    // Terminates because each rejection remedies a grievance that stays remedied, and there are finitely many.
    SwapAuthorisation obtainAuthorisation(std::size_t leftPosition) {
        TranspositionForm form{++report.formsFiled, leftPosition};
        const Appointees appointees = appointOfficials(form);
        while (const std::optional<ProceduralGrievance> grievance = circulate(form, appointees)) {
            ++report.rejectionsByGrievance[std::to_underlying(*grievance)];
            report.businessDaysElapsed += businessDaysPerRejectionLetter;
            form.remedy(*grievance);
        }
        return SwapAuthorisation{leftPosition};
    }

    Appointees appointOfficials(const TranspositionForm& form) const {
        Appointees appointees;
        appointees.fill(externalContractor);
        const std::size_t eligibleElementCount = values.size() - 2;
        const std::size_t elementsToAppoint = std::min(eligibleElementCount, appointeesPerForm);
        std::size_t position = form.serialNumber % values.size();
        for (std::size_t seat = 0; seat < elementsToAppoint;) {
            const bool isApplicant = position == form.leftPosition || position == form.leftPosition + 1;
            if (!isApplicant) {
                appointees[seat++] = appointElement(values[position]);
            }
            position = position + 1 == values.size() ? 0 : position + 1;
        }
        return appointees;
    }

    // A deputy's delegated authority covers one submission, so a resubmitted form visits the empty desk again.
    std::optional<ProceduralGrievance> circulate(const TranspositionForm& form, const Appointees& appointees) {
        ++report.submissionsReceived;
        report.businessDaysElapsed += businessDaysInTheInTray;
        const std::size_t seatOnLeave = form.serialNumber % signaturesRequired;
        for (std::size_t seat = 0; seat < signaturesRequired; ++seat) {
            const bool isOnLeave = seat == seatOnLeave;
            if (isOnLeave) {
                ++report.referralsToDeputy;
                report.businessDaysElapsed += businessDaysToDiscoverSomeoneIsOnLeave;
            }
            const Appointee& signatory = appointees[isOnLeave ? deputySeat : seat];
            if (!form.satisfies(signatory)) {
                report.signaturesVoidedByRejection += seat;
                return signatory.grievance;
            }
            ++report.signaturesCollected;
            report.signaturesByExternalContractors += signatory.isExternalContractor;
            report.businessDaysElapsed += businessDaysPerSignature;
        }
        return std::nullopt;
    }

    void carryOut(SwapAuthorisation authorisation) {
        std::swap(values[authorisation.leftPosition], values[authorisation.leftPosition + 1]);
        ++report.swapsAuthorised;
        report.businessDaysElapsed += businessDaysToMoveTheElements;
    }

    std::span<int> values;
    BureaucracyReport report;
};

}

// Sorts the values and returns the paperwork. No time passes except on the form.
inline BureaucracyReport sortThroughProperChannels(std::span<int> values) {
    return bureaucracy_sort_details::Secretariat{values}.processAllElements();
}

inline std::string renderAnnualReport(const BureaucracyReport& report) {
    using bureaucracy_sort_details::businessDaysPerYear;
    std::string text = std::format(
        "OFFICE OF ADJACENT AFFAIRS: ANNUAL REPORT\n"
        "In respect of {}\n\n"
        "Inspections conducted: {}\n"
        "Forms filed: {}\n"
        "Submissions received, including the same ones again: {}\n"
        "Rejections issued: {}\n",
        transpositionFormTitle, report.inspectionsConducted, report.formsFiled, report.submissionsReceived,
        report.rejectionsIssued());
    for (std::size_t index = 0; index < proceduralGrievanceCount; ++index) {
        text += std::format("  {}: {}\n", describeGrievance(static_cast<ProceduralGrievance>(index)),
                            report.rejectionsByGrievance[index]);
    }
    text += std::format(
        "Signatures collected: {}\n"
        "  of which voided when a later desk objected: {}\n"
        "  of which supplied by external contractors: {}\n"
        "Referrals to a deputy, the official being on leave: {}\n"
        "Swaps authorised: {}\n"
        "Business days elapsed: {} ({:.1f} working years, excluding the consultation)\n",
        report.signaturesCollected, report.signaturesVoidedByRejection, report.signaturesByExternalContractors,
        report.referralsToDeputy, report.swapsAuthorised, report.businessDaysElapsed,
        static_cast<double>(report.businessDaysElapsed) / static_cast<double>(businessDaysPerYear));
    return text;
}

inline void bureaucracy_sort(std::span<int> values) {
    sortThroughProperChannels(values);
}

}
