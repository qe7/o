#pragma once

#include <fcntl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace o::toolchain_details {

inline constexpr rlim_t toolAddressSpaceBytes = rlim_t{2} * 1024 * 1024 * 1024;

class TemporaryDirectory {
public:
    TemporaryDirectory() {
        std::string pathTemplate = (std::filesystem::temp_directory_path() / "o_sort_XXXXXX").string();
        if (::mkdtemp(pathTemplate.data()) == nullptr) {
            throw std::system_error(errno, std::generic_category(), "No workspace was made available for sorting");
        }
        path = pathTemplate;
    }

    ~TemporaryDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
        // remove_all needs a descriptor. When none are free the directory is still empty, and rmdir needs none.
        ::rmdir(path.c_str());
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    std::filesystem::path operator/(std::string_view fileName) const { return path / fileName; }

private:
    std::filesystem::path path;
};

inline std::string readFile(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

inline void writeFile(const std::filesystem::path& path, std::string_view contents) {
    std::ofstream file{path, std::ios::binary};
    file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    file.close();
    if (!file) {
        throw std::runtime_error("The unsorted array could not be written to " + path.string());
    }
}

inline void readSortedImage(const std::filesystem::path& path, std::span<int> values) {
    const std::string image = readFile(path);
    if (image.size() != values.size_bytes()) {
        throw std::runtime_error("The toolchain returned " + std::to_string(image.size()) + " bytes of sorted array where "
                                 + std::to_string(values.size_bytes()) + " were expected");
    }
    std::ranges::copy(image, reinterpret_cast<char*>(values.data()));
}

// Runs between fork and exec, so only async-signal-safe calls are allowed.
inline bool lowerLimit(int resource, rlim_t maximum) {
    rlimit limit{};
    if (::getrlimit(resource, &limit) != 0) {
        return false;
    }
    limit.rlim_max = std::min(limit.rlim_max, maximum);
    limit.rlim_cur = std::min(limit.rlim_cur, limit.rlim_max);
    return ::setrlimit(resource, &limit) == 0;
}

inline bool redirect(int descriptor, const char* path, int flags) {
    const int opened = ::open(path, flags, 0600);
    if (opened < 0) {
        return false;
    }
    if (opened == descriptor) {
        return true;
    }
    const bool isRedirected = ::dup2(opened, descriptor) >= 0;
    ::close(opened);
    return isRedirected;
}

[[noreturn]] inline void becomeTool(char* const* arguments, const char* outputPath, const char* errorPath,
                                    int startErrorDescriptor) {
    // Were the host running without standard streams, the pipe could sit on 0, 1 or 2 and be overwritten.
    const int safeDescriptor = ::fcntl(startErrorDescriptor, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
    if (safeDescriptor >= 0 && lowerLimit(RLIMIT_AS, toolAddressSpaceBytes) && lowerLimit(RLIMIT_CORE, 0)
        && redirect(STDIN_FILENO, "/dev/null", O_RDONLY)
        && redirect(STDOUT_FILENO, outputPath, O_WRONLY | O_CREAT | O_TRUNC)
        && redirect(STDERR_FILENO, errorPath, O_WRONLY | O_CREAT | O_TRUNC)) {
        ::execvp(arguments[0], arguments);
    }
    const int startError = errno;
    const int reportDescriptor = safeDescriptor >= 0 ? safeDescriptor : startErrorDescriptor;
    [[maybe_unused]] const ssize_t reported = ::write(reportDescriptor, &startError, sizeof startError);
    ::_exit(127);
}

inline std::string describeFailure(const std::string& tool, int waitStatus, const std::filesystem::path& errorPath) {
    const std::string outcome = WIFSIGNALED(waitStatus) ? "was stopped by signal " + std::to_string(WTERMSIG(waitStatus))
                                                        : "exited with status " + std::to_string(WEXITSTATUS(waitStatus));
    constexpr std::size_t longestQuote = 2000;
    return tool + " declined to sort the array and " + outcome + ". Its statement reads: "
           + readFile(errorPath).substr(0, longestQuote);
}

// Returns the error that prevented the tool from starting, if any. Throws when the tool started and then failed.
inline std::error_code runTool(std::vector<std::string> arguments, const TemporaryDirectory& workspace,
                               const std::filesystem::path& outputPath) {
    const std::filesystem::path errorPath = workspace / "errors";
    std::vector<char*> argumentPointers;
    for (std::string& argument : arguments) {
        argumentPointers.push_back(argument.data());
    }
    argumentPointers.push_back(nullptr);

    std::array<int, 2> startErrorPipe{};
    if (::pipe2(startErrorPipe.data(), O_CLOEXEC) != 0) {
        throw std::system_error(errno, std::generic_category(), "No pipe was available for sorting");
    }
    const auto [readDescriptor, writeDescriptor] = startErrorPipe;
    const pid_t child = ::fork();
    if (child == 0) {
        becomeTool(argumentPointers.data(), outputPath.c_str(), errorPath.c_str(), writeDescriptor);
    }
    const int forkError = errno;
    ::close(writeDescriptor);
    if (child < 0) {
        ::close(readDescriptor);
        throw std::system_error(forkError, std::generic_category(), "The sort could not be delegated");
    }

    int startError = 0;
    ssize_t startErrorSize;
    do {
        startErrorSize = ::read(readDescriptor, &startError, sizeof startError);
    } while (startErrorSize < 0 && errno == EINTR);
    ::close(readDescriptor);

    int waitStatus = 0;
    while (::waitpid(child, &waitStatus, 0) < 0) {
        if (errno != EINTR) {
            throw std::system_error(errno, std::generic_category(), "The outcome of the sort was never reported");
        }
    }
    if (startErrorSize == static_cast<ssize_t>(sizeof startError)) {
        return {startError, std::generic_category()};
    }
    if (!WIFEXITED(waitStatus) || WEXITSTATUS(waitStatus) != 0) {
        throw std::runtime_error(describeFailure(arguments.front(), waitStatus, errorPath));
    }
    return {};
}

inline void runFirstInstalledTool(std::initializer_list<std::string_view> candidates,
                                  const std::vector<std::string>& options, const TemporaryDirectory& workspace) {
    for (const std::string_view candidate : candidates) {
        std::vector<std::string> arguments{std::string{candidate}};
        arguments.insert(arguments.end(), options.begin(), options.end());
        const std::error_code startError = runTool(std::move(arguments), workspace, "/dev/null");
        if (!startError) {
            return;
        }
        if (startError != std::errc::no_such_file_or_directory) {
            throw std::system_error(startError, std::string{candidate} + " could not be started");
        }
    }
    throw std::runtime_error("Sorting requires " + std::string{*candidates.begin()} + ", which is not installed");
}

}
