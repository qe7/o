#pragma once

#include <fcntl.h>
#include <ftw.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace o {

inline constexpr std::size_t git_sort_comfortable_size = 20'000;

namespace git_sort_details {

class TemporaryDirectory {
public:
    TemporaryDirectory() {
        std::string pathTemplate = (std::filesystem::temp_directory_path() / "o-git-sort-XXXXXX").string();
        if (::mkdtemp(pathTemplate.data()) == nullptr) {
            throw std::system_error(errno, std::generic_category(), "git_sort could not find anywhere to rewrite history");
        }
        descriptorForCleanup = ::open(pathTemplate.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (descriptorForCleanup < 0) {
            const int openError = errno;
            ::rmdir(pathTemplate.c_str());
            throw std::system_error(openError, std::generic_category(), "git_sort could not guarantee a clean exit");
        }
        path = std::filesystem::absolute(pathTemplate);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    ~TemporaryDirectory() {
        // Unlike std::filesystem::remove_all, nftw can keep to a single descriptor. Giving back the reserved
        // one means cleaning up works even when running out of descriptors is what went wrong.
        ::close(descriptorForCleanup);
        constexpr int largestDescriptorCount = 1;
        ::nftw(path.c_str(), removeEntry, largestDescriptorCount, FTW_DEPTH | FTW_PHYS);
    }

    std::filesystem::path operator/(std::string_view name) const { return path / name; }

private:
    static int removeEntry(const char* entry, const struct stat*, int, struct FTW*) {
        ::remove(entry);
        return 0;
    }

    std::filesystem::path path;
    int descriptorForCleanup = -1;
};

class SpawnFileActions {
public:
    SpawnFileActions() { requireSuccess(::posix_spawn_file_actions_init(&actions)); }
    SpawnFileActions(const SpawnFileActions&) = delete;
    SpawnFileActions& operator=(const SpawnFileActions&) = delete;
    ~SpawnFileActions() { ::posix_spawn_file_actions_destroy(&actions); }

    void open(int descriptor, const std::filesystem::path& path, int flags) {
        requireSuccess(::posix_spawn_file_actions_addopen(&actions, descriptor, path.c_str(), flags, 0600));
    }

    const posix_spawn_file_actions_t* get() const { return &actions; }

private:
    static void requireSuccess(int errorNumber) {
        if (errorNumber != 0) {
            throw std::system_error(errorNumber, std::generic_category(), "git_sort could not prepare a child process");
        }
    }

    posix_spawn_file_actions_t actions;
};

inline std::vector<std::string> isolatedEnvironment(const std::filesystem::path& repository) {
    std::vector<std::string> environment;
    for (char** variable = environ; variable != nullptr && *variable != nullptr; ++variable) {
        if (!std::string_view{*variable}.starts_with("GIT_")) {
            environment.emplace_back(*variable);
        }
    }
    environment.push_back("GIT_DIR=" + repository.string());
    environment.emplace_back("GIT_CONFIG_GLOBAL=/dev/null");
    environment.emplace_back("GIT_CONFIG_SYSTEM=/dev/null");
    environment.emplace_back("GIT_CONFIG_NOSYSTEM=1");
    // Without this, git explodes small imports into one loose object file per commit.
    environment.emplace_back("GIT_CONFIG_COUNT=1");
    environment.emplace_back("GIT_CONFIG_KEY_0=fastimport.unpackLimit");
    environment.emplace_back("GIT_CONFIG_VALUE_0=1");
    return environment;
}

inline std::vector<char*> nullTerminatedPointers(std::vector<std::string>& strings) {
    std::vector<char*> pointers;
    pointers.reserve(strings.size() + 1);
    for (std::string& string : strings) {
        pointers.push_back(string.data());
    }
    pointers.push_back(nullptr);
    return pointers;
}

class ThrowawayRepository {
public:
    ThrowawayRepository() : environment(isolatedEnvironment(directory / "repository")) {
        // An empty template directory means the repository is born without hooks.
        runGit({"init", "--quiet", "--bare", "--template="}, "/dev/null", "/dev/null");
    }

    std::filesystem::path file(std::string_view name) const { return directory / name; }

    void runGit(std::vector<std::string> arguments,
                const std::filesystem::path& standardInput,
                const std::filesystem::path& standardOutput) {
        arguments.insert(arguments.begin(), "git");
        const std::string subcommand = arguments[1];
        const std::filesystem::path complaints = file("complaints");

        SpawnFileActions fileActions;
        fileActions.open(STDIN_FILENO, standardInput, O_RDONLY);
        fileActions.open(STDOUT_FILENO, standardOutput, O_WRONLY | O_CREAT | O_TRUNC);
        fileActions.open(STDERR_FILENO, complaints, O_WRONLY | O_CREAT | O_TRUNC);

        pid_t child = 0;
        const int spawnError = ::posix_spawnp(&child, "git", fileActions.get(), nullptr,
                                              nullTerminatedPointers(arguments).data(),
                                              nullTerminatedPointers(environment).data());
        if (spawnError != 0) {
            throw std::system_error(spawnError, std::generic_category(), "git_sort requires git, which declined to start");
        }

        int status = 0;
        while (::waitpid(child, &status, 0) == -1) {
            if (errno != EINTR) {
                throw std::system_error(errno, std::generic_category(), "git_sort lost track of git");
            }
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            std::string firstComplaint;
            std::ifstream complaintStream{complaints};
            std::getline(complaintStream, firstComplaint);
            throw std::runtime_error("git_sort: git " + subcommand + " did not approve: " + firstComplaint);
        }
    }

private:
    TemporaryDirectory directory;
    std::vector<std::string> environment;
};

inline constexpr std::int64_t smallestInt = std::numeric_limits<int>::min();
inline constexpr std::int64_t largestTimestamp = std::numeric_limits<int>::max() - smallestInt;

inline std::int64_t timestampFor(int value) {
    return value - smallestInt;
}

inline int valueFor(std::int64_t timestamp) {
    if (timestamp < 0 || timestamp > largestTimestamp) {
        throw std::runtime_error("git_sort: git log reported a date on which nothing happened");
    }
    return static_cast<int>(timestamp + smallestInt);
}

inline void finishWriting(std::ofstream& stream) {
    stream.close();
    if (!stream) {
        throw std::runtime_error("git_sort: history could not be written down");
    }
}

inline void writeImportStream(const std::filesystem::path& path, std::span<const int> values) {
    std::ofstream stream{path};
    stream << "feature done\n";
    std::size_t ordinal = 0;
    for (const int value : values) {
        ++ordinal;
        // The ordinal in the message keeps the commits of equal values from hashing to the same object.
        const std::string message = "Add element " + std::to_string(ordinal);
        // Resetting the branch makes the next commit a root. Git only discovers a parent by visiting
        // its child, so a linear chain would come back in chain order whatever its dates say.
        stream << "reset refs/heads/main\n"
               << "commit refs/heads/main\n"
               << "mark :" << ordinal << '\n'
               << "committer O(no) <nobody@example.invalid> " << timestampFor(value) << " +0000\n"
               << "data " << message.size() << '\n'
               << message << '\n';
    }
    stream << "done\n";
    finishWriting(stream);
}

inline void writeCommitNames(const std::filesystem::path& marksPath, const std::filesystem::path& commitNamesPath) {
    std::ifstream marks{marksPath};
    std::ofstream commitNames{commitNamesPath};
    std::string mark;
    std::string commitName;
    while (marks >> mark >> commitName) {
        commitNames << commitName << '\n';
    }
    finishWriting(commitNames);
}

inline std::vector<int> readValues(const std::filesystem::path& timestampsPath, std::size_t expectedCount) {
    std::ifstream timestamps{timestampsPath};
    std::vector<int> values;
    values.reserve(expectedCount);
    std::int64_t timestamp = 0;
    while (timestamps >> timestamp) {
        values.push_back(valueFor(timestamp));
    }
    if (!timestamps.eof() || values.size() != expectedCount) {
        throw std::runtime_error("git_sort: git log does not remember every commit");
    }
    return values;
}

}

inline void git_sort(std::span<int> values) {
    using namespace git_sort_details;
    if (values.empty()) {
        return;
    }

    ThrowawayRepository repository;
    const std::filesystem::path importStream = repository.file("import-stream");
    const std::filesystem::path marks = repository.file("marks");
    const std::filesystem::path commitNames = repository.file("commit-names");
    const std::filesystem::path timestamps = repository.file("timestamps");

    writeImportStream(importStream, values);
    repository.runGit({"fast-import", "--quiet", "--export-marks=" + marks.string()},
                      importStream, "/dev/null");
    writeCommitNames(marks, commitNames);
    repository.runGit({"log", "--stdin", "--reverse", "--format=%ct"}, commitNames, timestamps);

    std::ranges::copy(readValues(timestamps, values.size()), values.begin());
}

}
