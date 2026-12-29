#pragma once

#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <span>
#include <stdexcept>
#include <system_error>
#include <vector>

#include <pthread.h>
#include <signal.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace o {

inline constexpr std::size_t signal_sort_comfortable_size = 32768;

namespace signal_sort_details {

inline constexpr unsigned bitsPerDigit = 4;
inline constexpr std::size_t digitCount = std::size_t{1} << bitsPerDigit;
inline constexpr unsigned bitsPerValue = 32;
static_assert(sizeof(int) * CHAR_BIT == bitsPerValue);

// The kernel finds the next signal by walking a linked list under a spinlock, so a full queue costs quadratic time.
// The queue allowance is also shared with every other process of the same user.
inline constexpr std::size_t longestPoliteRun = 1024;

// Tags the upper half of the payload. No user-space pointer looks like this, so a stranger's payload is recognisable.
inline constexpr std::uint64_t signatureMask = 0xFFFF'FFFF'0000'0000;
inline constexpr std::uint64_t signature = 0x0BAD'50F7'0000'0000;
static_assert(sizeof(void*) == sizeof(std::uint64_t));

inline std::size_t digitOf(int value, unsigned shift) {
    constexpr std::uint32_t signBit = std::uint32_t{1} << (bitsPerValue - 1);
    const std::uint32_t orderedBits = static_cast<std::uint32_t>(value) ^ signBit;
    return (orderedBits >> shift) & (digitCount - 1);
}

class Correspondence {
public:
    Correspondence() {
        sigset_t alreadyPending;
        if (sigpending(&alreadyPending) != 0) {
            throw std::system_error(errno, std::generic_category(), "signal_sort could not check its mail");
        }
        sigemptyset(&watchedSignals);
        std::size_t chosenCount = 0;
        for (int signalNumber = SIGRTMIN; signalNumber <= SIGRTMAX && chosenCount < digitCount; ++signalNumber) {
            if (sigismember(&alreadyPending, signalNumber) == 0) {
                signalForDigit[chosenCount++] = signalNumber;
                sigaddset(&watchedSignals, signalNumber);
            }
        }
        if (chosenCount < digitCount) {
            throw std::runtime_error("signal_sort needs sixteen real-time signals that nobody else is waiting for");
        }
        const int maskError = pthread_sigmask(SIG_BLOCK, &watchedSignals, &previousMask);
        if (maskError != 0) {
            throw std::system_error(maskError, std::generic_category(), "signal_sort could not ask for quiet");
        }
    }

    Correspondence(const Correspondence&) = delete;
    Correspondence& operator=(const Correspondence&) = delete;

    ~Correspondence() {
        discardUnread();
        for (siginfo_t& letter : misdirectedLetters) {
            forward(letter);
        }
        pthread_sigmask(SIG_SETMASK, &previousMask, nullptr);
    }

    void sort(std::span<int> values) {
        if (values.size() < 2) {
            return;
        }
        if (values.size() <= longestRun && trySortRun(values)) {
            return;
        }
        const std::size_t middle = values.size() / 2;
        sort(values.first(middle));
        sort(values.subspan(middle));
        std::inplace_merge(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(middle), values.end());
    }

private:
    static void forward(siginfo_t& letter) {
        // The kernel lets a thread forge these codes only when writing to itself, and refuses them for the process.
        const bool mustBeSentToSelf = letter.si_code >= 0 || letter.si_code == SI_TKILL;
        if (mustBeSentToSelf) {
            syscall(SYS_rt_tgsigqueueinfo, getpid(), gettid(), letter.si_signo, &letter);
        } else {
            syscall(SYS_rt_sigqueueinfo, getpid(), letter.si_signo, &letter);
        }
    }

    // On false the queue was too short for the run, which is still a permutation of its input, and longestRun has shrunk.
    bool trySortRun(std::span<int> run) {
        for (unsigned shift = 0; shift < bitsPerValue; shift += bitsPerDigit) {
            for (std::size_t sentCount = 0; sentCount < run.size(); ++sentCount) {
                if (!trySend(run[sentCount], shift)) {
                    discardUnread();
                    if (sentCount == 0) {
                        throw std::system_error(EAGAIN, std::generic_category(),
                                                "signal_sort may not send itself a single signal");
                    }
                    longestRun = sentCount;
                    return false;
                }
            }
            for (int& received : std::span{receivedValues}.first(run.size())) {
                if (!tryReceive(received)) {
                    throw std::runtime_error("signal_sort did not receive everything it sent to itself");
                }
            }
            std::ranges::copy(std::span{receivedValues}.first(run.size()), run.begin());
        }
        return true;
    }

    bool trySend(int value, unsigned shift) {
        sigval payload{};
        payload.sival_ptr = reinterpret_cast<void*>(signature | static_cast<std::uint32_t>(value));
        const int sendError = pthread_sigqueue(pthread_self(), signalForDigit[digitOf(value, shift)], payload);
        if (sendError != 0 && sendError != EAGAIN) {
            throw std::system_error(sendError, std::generic_category(), "signal_sort could not write to itself");
        }
        return sendError == 0;
    }

    bool tryReceive(int& value) {
        constexpr timespec noPatience{};
        while (true) {
            siginfo_t letter;
            if (sigtimedwait(&watchedSignals, &letter, &noPatience) < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return false;
            }
            const auto payload = reinterpret_cast<std::uint64_t>(letter.si_value.sival_ptr);
            const bool isOwnLetter =
                letter.si_code == SI_QUEUE && letter.si_pid == getpid() && (payload & signatureMask) == signature;
            if (isOwnLetter) {
                value = static_cast<int>(static_cast<std::uint32_t>(payload));
                return true;
            }
            misdirectedLetters.push_back(letter);
        }
    }

    void discardUnread() {
        int unread;
        while (tryReceive(unread)) {
        }
    }

    std::array<int, digitCount> signalForDigit{};
    sigset_t watchedSignals;
    sigset_t previousMask;
    std::size_t longestRun = longestPoliteRun;
    std::array<int, longestPoliteRun> receivedValues{};
    std::vector<siginfo_t> misdirectedLetters;
};

}

inline void signal_sort(std::span<int> values) {
    if (values.size() < 2) {
        return;
    }
    signal_sort_details::Correspondence correspondence;
    correspondence.sort(values);
}

}
