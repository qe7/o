#pragma once

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <span>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace o {

inline constexpr std::size_t mutually_assured_sort_comfortable_size = 1024;

namespace mutually_assured_sort_details {

inline constexpr std::size_t maximumPowerCount = 64;

struct Territory {
    std::size_t firstBorder;
    std::size_t endBorder;
};

// Border b lies between values[b] and values[b + 1]. A settled border is known to be in order.
// Every member is guarded by theButton.
class Conflict {
public:
    explicit Conflict(std::span<int> contestedValues)
        : values{contestedValues},
          borderIsSettled(contestedValues.size() - 1, false),
          unsettledBorderCount{contestedValues.size() - 1} {}

    void fight() {
        const std::size_t powerCount = std::min(values.size(), maximumPowerCount);
        std::vector<std::thread> powers;
        powers.reserve(powerCount);

        // Holding the mutex during mobilisation means nobody strikes until everybody has arrived.
        std::unique_lock launchKey{theButton};
        try {
            for (std::size_t power = 0; power < powerCount; ++power) {
                powers.emplace_back(&Conflict::wageWar, this, territoryOf(power, powerCount));
            }
        } catch (...) {
            isCalledOff = true;
            launchKey.unlock();
            joinAll(powers);
            throw std::system_error{std::make_error_code(std::errc::resource_unavailable_try_again),
                                    "mutually_assured_sort: a power failed to mobilise"};
        }
        launchKey.unlock();
        joinAll(powers);
    }

private:
    Territory territoryOf(std::size_t power, std::size_t powerCount) const {
        const std::size_t smallestBlocSize = values.size() / powerCount;
        const std::size_t enlargedBlocCount = values.size() % powerCount;
        const auto startOfBloc = [&](std::size_t bloc) {
            return bloc * smallestBlocSize + std::min(bloc, enlargedBlocCount);
        };
        return {startOfBloc(power), std::min(startOfBloc(power + 1), borderIsSettled.size())};
    }

    void wageWar(Territory territory) {
        while (true) {
            std::unique_lock possession{theButton};
            std::size_t grievance = territory.endBorder;
            // A power without a grievance must sleep. If it could retake the mutex, an unfair
            // scheduler could let it do so forever and the conflict would never end.
            worldNews.wait(possession, [&] {
                grievance = findUnsettledBorder(territory);
                return grievance != territory.endBorder || isOver();
            });
            if (isOver()) {
                return;
            }
            settleBorder(grievance);
        }
    }

    bool isOver() const {
        return isCalledOff || unsettledBorderCount == 0;
    }

    std::size_t findUnsettledBorder(Territory territory) const {
        std::size_t border = territory.firstBorder;
        while (border < territory.endBorder && borderIsSettled[border]) {
            ++border;
        }
        return border;
    }

    void settleBorder(std::size_t border) {
        const bool isAggrieved = values[border] > values[border + 1];
        borderIsSettled[border] = true;
        --unsettledBorderCount;
        if (isAggrieved) {
            std::swap(values[border], values[border + 1]);
            if (border > 0) {
                unsettleBorder(border - 1);
            }
            if (border + 1 < borderIsSettled.size()) {
                unsettleBorder(border + 1);
            }
        }
        if (isAggrieved || isOver()) {
            worldNews.notify_all();
        }
    }

    void unsettleBorder(std::size_t border) {
        if (borderIsSettled[border]) {
            borderIsSettled[border] = false;
            ++unsettledBorderCount;
        }
    }

    static void joinAll(std::vector<std::thread>& powers) {
        for (std::thread& power : powers) {
            power.join();
        }
    }

    std::mutex theButton;
    std::condition_variable worldNews;
    std::span<int> values;
    std::vector<bool> borderIsSettled;
    std::size_t unsettledBorderCount;
    bool isCalledOff = false;
};

}

inline void mutually_assured_sort(std::span<int> values) {
    if (values.size() < 2) {
        return;
    }
    mutually_assured_sort_details::Conflict{values}.fight();
}

}
