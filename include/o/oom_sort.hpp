#pragma once

#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

namespace o {

inline constexpr std::size_t oom_sort_comfortable_size = 128;

namespace oom_sort_details {

inline constexpr unsigned bitsPerDigit = 4;
inline constexpr unsigned digitCount = 1U << bitsPerDigit;
inline constexpr unsigned bitsPerValue = 32;
static_assert(sizeof(int) * CHAR_BIT == bitsPerValue);

inline constexpr std::size_t largestHousehold = 64;
inline constexpr std::size_t bytesPerRound = 256 * 1024;

// Lets the child's stack grow a little without costing it a round.
inline constexpr std::size_t toleranceBytes = bytesPerRound / 2;

enum class Report : unsigned char { Allocated, OutOfMemory, OutOfMemoryTooEarly, CouldNotPrepare };

inline unsigned digitOf(int value, unsigned shift) {
    constexpr std::uint32_t signBit = std::uint32_t{1} << (bitsPerValue - 1);
    const std::uint32_t orderedBits = static_cast<std::uint32_t>(value) ^ signBit;
    return (orderedBits >> shift) & (digitCount - 1);
}

class FileDescriptor {
public:
    explicit FileDescriptor(int number) : number(number) {}
    FileDescriptor(FileDescriptor&& other) noexcept : number(std::exchange(other.number, -1)) {}
    FileDescriptor& operator=(FileDescriptor&&) = delete;
    ~FileDescriptor() {
        if (number >= 0) {
            close(number);
        }
    }

    int get() const { return number; }

private:
    int number;
};

// A child that ran the caller's signal handlers would be running arbitrary code in a copy of a threaded process.
class SignalSilence {
public:
    SignalSilence() {
        sigset_t everySignal;
        sigfillset(&everySignal);
        pthread_sigmask(SIG_SETMASK, &everySignal, &previousMask);
    }
    SignalSilence(const SignalSilence&) = delete;
    SignalSilence& operator=(const SignalSilence&) = delete;
    ~SignalSilence() { pthread_sigmask(SIG_SETMASK, &previousMask, nullptr); }

private:
    sigset_t previousMask;
};

template <typename Message>
bool trySend(int socket, Message message) {
    ssize_t sentBytes;
    do {
        sentBytes = send(socket, &message, sizeof(message), MSG_NOSIGNAL);
    } while (sentBytes < 0 && errno == EINTR);
    return sentBytes == sizeof(message);
}

template <typename Message>
bool tryReceive(int socket, Message& message) {
    ssize_t receivedBytes;
    do {
        receivedBytes = recv(socket, &message, sizeof(message), 0);
    } while (receivedBytes < 0 && errno == EINTR);
    return receivedBytes == sizeof(message);
}

// Everything below until _exit runs in a fork of a possibly multithreaded process, so it only makes bare system calls.

inline std::size_t readAddressSpacePages() {
    const int statistics = open("/proc/self/statm", O_RDONLY | O_CLOEXEC);
    if (statistics < 0) {
        return 0;
    }
    std::array<char, 128> text;
    const ssize_t length = read(statistics, text.data(), text.size());
    close(statistics);
    std::size_t pages = 0;
    for (ssize_t i = 0; i < length && text[static_cast<std::size_t>(i)] >= '0'; ++i) {
        pages = pages * 10 + static_cast<std::size_t>(text[static_cast<std::size_t>(i)] - '0');
    }
    return pages;
}

inline bool tryLimitAddressSpace(unsigned allowedRounds, std::size_t pageBytes) {
    const std::size_t currentPages = readAddressSpacePages();
    if (currentPages == 0) {
        return false;
    }
    const rlim_t limitBytes = currentPages * pageBytes + allowedRounds * bytesPerRound + toleranceBytes;
    const rlimit limit{.rlim_cur = limitBytes, .rlim_max = limitBytes};
    return setrlimit(RLIMIT_AS, &limit) == 0;
}

[[noreturn]] inline void liveAsChild(int parentSocket, unsigned allowedRounds, std::size_t pageBytes, pid_t parent) {
    const bool willDieWithParent = prctl(PR_SET_PDEATHSIG, SIGKILL) == 0;
    const bool isOrphan = getppid() != parent;
    if (isOrphan) {
        _exit(1);
    }
    const bool isPrepared = willDieWithParent && tryLimitAddressSpace(allowedRounds, pageBytes);

    unsigned round;
    while (tryReceive(parentSocket, round)) {
        if (!isPrepared) {
            trySend(parentSocket, Report::CouldNotPrepare);
            _exit(1);
        }
        const void* memory = mmap(nullptr, bytesPerRound, PROT_READ | PROT_WRITE,
                                  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (memory == MAP_FAILED) {
            // A refusal before the allowance is spent came from the machine, not from the limit, and orders nothing.
            trySend(parentSocket, round == allowedRounds ? Report::OutOfMemory : Report::OutOfMemoryTooEarly);
            _exit(0);
        }
        trySend(parentSocket, Report::Allocated);
    }
    _exit(1);
}

class Child {
public:
    Child(int value, unsigned allowedRounds) : Child(value, allowedRounds, createSocketPair()) {}
    Child(Child&& other) noexcept
        : inheritedValue(other.inheritedValue), socket(std::move(other.socket)), id(std::exchange(other.id, -1)) {}
    Child& operator=(Child&&) = delete;
    ~Child() {
        if (id > 0) {
            kill(id, SIGKILL);
            reap();
        }
    }

    int value() const { return inheritedValue; }

    void orderAllocation(unsigned round) const {
        if (!trySend(socket.get(), round)) {
            throw std::runtime_error("oom_sort lost contact with a child");
        }
    }

    bool hasRunOutOfMemory() const {
        Report report;
        if (!tryReceive(socket.get(), report)) {
            throw std::runtime_error("oom_sort lost a child to something other than hunger");
        }
        switch (report) {
        case Report::Allocated:
            return false;
        case Report::OutOfMemory:
            return true;
        case Report::OutOfMemoryTooEarly:
            throw std::runtime_error("oom_sort ran out of memory in the wrong order");
        case Report::CouldNotPrepare:
            break;
        }
        throw std::runtime_error("oom_sort could not limit a child's memory");
    }

    void reap() {
        while (waitpid(id, nullptr, __WALL) < 0 && errno == EINTR) {
        }
        id = -1;
    }

private:
    struct SocketPair {
        FileDescriptor parentEnd;
        FileDescriptor childEnd;
    };

    static SocketPair createSocketPair() {
        std::array<int, 2> ends;
        if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, ends.data()) != 0) {
            throw std::system_error(errno, std::generic_category(), "oom_sort could not open a line to its child");
        }
        return {FileDescriptor{ends[0]}, FileDescriptor{ends[1]}};
    }

    Child(int value, unsigned allowedRounds, SocketPair sockets)
        : inheritedValue(value), socket(std::move(sockets.parentEnd)) {
        const auto pageBytes = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
        const pid_t parent = getpid();

        // A fork that raises no SIGCHLD: the caller's handler is not disturbed, and neither its wait(-1) nor an ignored
        // SIGCHLD can reap the child early and leave us holding a process id that belongs to somebody else.
        id = static_cast<pid_t>(syscall(SYS_clone, 0, nullptr, nullptr, nullptr, 0));
        if (id == 0) {
            liveAsChild(sockets.childEnd.get(), allowedRounds, pageBytes, parent);
        }
        if (id < 0) {
            throw std::system_error(errno, std::generic_category(), "oom_sort could not have a child");
        }
    }

    int inheritedValue;
    FileDescriptor socket;
    pid_t id = -1;
};

inline void sortHouseholdByDigit(std::span<int> household, unsigned shift) {
    std::vector<Child> children;
    children.reserve(household.size());
    for (const int value : household) {
        children.emplace_back(value, digitOf(value, shift));
    }

    std::vector<int> deathOrder;
    deathOrder.reserve(household.size());
    std::vector<Child*> survivors;
    survivors.reserve(children.size());
    for (Child& child : children) {
        survivors.push_back(&child);
    }

    for (unsigned round = 0; round < digitCount; ++round) {
        for (const Child* child : survivors) {
            child->orderAllocation(round);
        }
        std::vector<Child*> remaining;
        remaining.reserve(survivors.size());
        for (Child* child : survivors) {
            if (child->hasRunOutOfMemory()) {
                deathOrder.push_back(child->value());
                child->reap();
            } else {
                remaining.push_back(child);
            }
        }
        survivors = std::move(remaining);
    }
    if (!survivors.empty()) {
        throw std::runtime_error("oom_sort has a child that will not run out of memory");
    }
    std::ranges::copy(deathOrder, household.begin());
}

inline void sortAnySize(std::span<int> values) {
    if (values.size() < 2) {
        return;
    }
    if (values.size() <= largestHousehold) {
        for (unsigned shift = 0; shift < bitsPerValue; shift += bitsPerDigit) {
            sortHouseholdByDigit(values, shift);
        }
        return;
    }
    const std::size_t middle = values.size() / 2;
    sortAnySize(values.first(middle));
    sortAnySize(values.subspan(middle));
    std::inplace_merge(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(middle), values.end());
}

}

inline void oom_sort(std::span<int> values) {
    const oom_sort_details::SignalSilence silence;
    oom_sort_details::sortAnySize(values);
}

}
