#pragma once

#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <csetjmp>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <span>
#include <system_error>
#include <utility>

namespace o {

inline constexpr std::size_t segfault_sort_comfortable_size = 1000;

namespace segfault_sort_details {

struct SortInProgress {
    int* values = nullptr;
    std::size_t count = 0;
    // Volatile so that it is really in memory, and in order with the volatile probe, whenever the handler runs.
    volatile std::size_t position = 0;
    std::uintptr_t forbiddenPageAddress = 0;
    std::size_t pageSizeBytes = 0;
    sigjmp_buf resumePoint{};
    struct sigaction previousAction{};
};

// A signal handler is told nothing about its caller, so the state is global and only one sort may run at a time.
inline SortInProgress sortInProgress;
inline std::mutex oneSortAtATime;

[[noreturn]] inline void throwSystemError(int errorNumber, const char* message) {
    throw std::system_error(errorNumber, std::generic_category(), message);
}

class ProbePages {
public:
    ProbePages() {
        void* const mapping =
            mmap(nullptr, 2 * pageSizeBytes_, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (mapping == MAP_FAILED) {
            throwSystemError(errno, "segfault_sort: could not obtain memory to be denied access to");
        }
        permittedPage_ = static_cast<volatile char*>(mapping);
        if (mprotect(mapping, pageSizeBytes_, PROT_READ) != 0) {
            const int errorNumber = errno;
            munmap(mapping, 2 * pageSizeBytes_);
            throwSystemError(errorNumber, "segfault_sort: could not make half of the memory legal");
        }
    }

    ~ProbePages() { munmap(const_cast<char*>(permittedPage_), 2 * pageSizeBytes_); }

    ProbePages(const ProbePages&) = delete;
    ProbePages& operator=(const ProbePages&) = delete;

    const volatile char* permittedPage() const { return permittedPage_; }
    std::uintptr_t forbiddenPageAddress() const {
        return reinterpret_cast<std::uintptr_t>(permittedPage_) + pageSizeBytes_;
    }
    std::size_t pageSizeBytes() const { return pageSizeBytes_; }

private:
    std::size_t pageSizeBytes_ = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
    volatile char* permittedPage_ = nullptr;
};

inline void forwardToPreviousAction(int signalNumber, siginfo_t* signalInformation, void* interruptedContext) {
    struct sigaction& previousAction = sortInProgress.previousAction;
    const struct sigaction actionToRun = previousAction;
    const bool wasSentByProcess = signalInformation->si_code <= 0;
    const bool isPlainHandler = (actionToRun.sa_flags & SA_SIGINFO) == 0;

    if (isPlainHandler && actionToRun.sa_handler == SIG_IGN && wasSentByProcess) {
        return;
    }
    // The kernel does not let a genuine fault be ignored, so SIG_IGN ends the process here just as SIG_DFL does.
    if (isPlainHandler && (actionToRun.sa_handler == SIG_DFL || actionToRun.sa_handler == SIG_IGN)) {
        struct sigaction defaultAction{};
        defaultAction.sa_handler = SIG_DFL;
        sigaction(SIGSEGV, &defaultAction, nullptr);
        if (wasSentByProcess) {
            raise(SIGSEGV);
        }
        // Returning from a genuine fault repeats it, so the core dump shows the instruction at fault.
        return;
    }

    if ((actionToRun.sa_flags & SA_RESETHAND) != 0) {
        previousAction = {};
        previousAction.sa_handler = SIG_DFL;
    }
    sigset_t signalsToBlock = actionToRun.sa_mask;
    if ((actionToRun.sa_flags & SA_NODEFER) == 0) {
        sigaddset(&signalsToBlock, SIGSEGV);
    }
    // Returning from the signal restores the interrupted mask, so nothing has to undo this.
    pthread_sigmask(SIG_BLOCK, &signalsToBlock, nullptr);
    if (isPlainHandler) {
        actionToRun.sa_handler(signalNumber);
    } else {
        actionToRun.sa_sigaction(signalNumber, signalInformation, interruptedContext);
    }
}

inline bool isOurFault(const siginfo_t& signalInformation) {
    const auto faultAddress = reinterpret_cast<std::uintptr_t>(signalInformation.si_addr);
    return signalInformation.si_code == SEGV_ACCERR && sortInProgress.forbiddenPageAddress != 0 &&
           faultAddress - sortInProgress.forbiddenPageAddress < sortInProgress.pageSizeBytes;
}

inline void swapAndStepBack(int signalNumber, siginfo_t* signalInformation, void* interruptedContext) {
    if (!isOurFault(*signalInformation)) {
        const int interruptedErrorNumber = errno;
        forwardToPreviousAction(signalNumber, signalInformation, interruptedContext);
        errno = interruptedErrorNumber;
        return;
    }
    const std::size_t position = sortInProgress.position;
    std::swap(sortInProgress.values[position - 1], sortInProgress.values[position]);
    if (position > 1) {
        sortInProgress.position = position - 1;
    }
    siglongjmp(sortInProgress.resumePoint, 1);
}

class SegmentationFaultHandler {
public:
    SegmentationFaultHandler() {
        struct sigaction action{};
        action.sa_sigaction = swapAndStepBack;
        sigemptyset(&action.sa_mask);
        // SA_NODEFER leaves the signal mask untouched, so siglongjmp has no mask to restore on each swap.
        // SA_ONSTACK lets another thread's stack overflow still reach the handler it installed for that.
        action.sa_flags = SA_SIGINFO | SA_NODEFER | SA_ONSTACK;

        // Read separately first: another thread may fault the moment the new handler is in place.
        if (sigaction(SIGSEGV, nullptr, &sortInProgress.previousAction) != 0 ||
            sigaction(SIGSEGV, &action, nullptr) != 0) {
            throwSystemError(errno, "segfault_sort: could not arrange to survive the algorithm");
        }

        // A fault raised while SIGSEGV is blocked kills the process without consulting any handler.
        sigset_t segmentationFaultOnly;
        sigemptyset(&segmentationFaultOnly);
        sigaddset(&segmentationFaultOnly, SIGSEGV);
        const int errorNumber = pthread_sigmask(SIG_UNBLOCK, &segmentationFaultOnly, &previousMask_);
        if (errorNumber != 0) {
            sigaction(SIGSEGV, &sortInProgress.previousAction, nullptr);
            throwSystemError(errorNumber, "segfault_sort: this thread declines to be notified of its faults");
        }
    }

    ~SegmentationFaultHandler() {
        pthread_sigmask(SIG_SETMASK, &previousMask_, nullptr);
        sigaction(SIGSEGV, &sortInProgress.previousAction, nullptr);
    }

    SegmentationFaultHandler(const SegmentationFaultHandler&) = delete;
    SegmentationFaultHandler& operator=(const SegmentationFaultHandler&) = delete;

private:
    sigset_t previousMask_{};
};

// Kept out of line, and free of locals that change or need destroying, because siglongjmp re-enters it.
[[gnu::noinline]] inline void walkForwardUntilNothingFaults(const volatile char* permittedPage) {
    sigsetjmp(sortInProgress.resumePoint, 0);
    while (sortInProgress.position < sortInProgress.count) {
        const std::size_t position = sortInProgress.position;
        const bool isOutOfOrder = sortInProgress.values[position - 1] > sortInProgress.values[position];
        static_cast<void>(permittedPage[isOutOfOrder * sortInProgress.pageSizeBytes]);
        sortInProgress.position = position + 1;
    }
}

}

// Replaces the process-wide SIGSEGV action while it runs. Faults that are not its own go to the action it
// replaced. Concurrent calls take turns; no other code may change the SIGSEGV action in the meantime.
inline void segfault_sort(std::span<int> values) {
    using namespace segfault_sort_details;

    if (values.size() < 2) {
        return;
    }
    const std::scoped_lock lock{oneSortAtATime};
    const ProbePages probePages;
    sortInProgress.values = values.data();
    sortInProgress.count = values.size();
    sortInProgress.position = 1;
    sortInProgress.pageSizeBytes = probePages.pageSizeBytes();
    sortInProgress.forbiddenPageAddress = probePages.forbiddenPageAddress();

    const SegmentationFaultHandler handler;
    walkForwardUntilNothingFaults(probePages.permittedPage());
}

}
