#pragma once

#include <fcntl.h>
#include <ftw.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace o {

inline constexpr std::size_t inode_sort_comfortable_size = 4'096;

namespace inode_sort_details {

[[noreturn]] inline void throwSystemError(const char* message) {
    throw std::system_error(errno, std::generic_category(), message);
}

class TemporaryDirectory {
public:
    TemporaryDirectory() {
        std::string pathTemplate = (std::filesystem::temp_directory_path() / "o-inode-sort-XXXXXX").string();
        if (::mkdtemp(pathTemplate.data()) == nullptr) {
            throwSystemError("inode_sort was not granted a directory");
        }
        path = std::filesystem::absolute(pathTemplate);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    ~TemporaryDirectory() {
        // Unlike std::filesystem::remove_all, nftw can keep to a single descriptor, so cleaning up
        // still works when descriptors are scarce.
        constexpr int largestDescriptorCount = 1;
        ::nftw(path.c_str(), removeEntry, largestDescriptorCount, FTW_DEPTH | FTW_PHYS);
        // With no descriptor free at all, the directory is still empty, and rmdir needs none.
        ::rmdir(path.c_str());
    }

    const char* name() const { return path.c_str(); }

private:
    static int removeEntry(const char* entry, const struct stat*, int, struct FTW*) {
        ::remove(entry);
        return 0;
    }

    std::filesystem::path path;
};

class DirectoryDescriptor {
public:
    DirectoryDescriptor(int parentDescriptor, const char* name)
        : descriptor(::openat(parentDescriptor, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)) {
        if (descriptor == -1 && errno != ENOENT) {
            throwSystemError("inode_sort could not enter one of its own directories");
        }
    }

    DirectoryDescriptor(const DirectoryDescriptor&) = delete;
    DirectoryDescriptor& operator=(const DirectoryDescriptor&) = delete;

    ~DirectoryDescriptor() {
        if (exists()) {
            ::close(descriptor);
        }
    }

    bool exists() const { return descriptor != -1; }
    int get() const { return descriptor; }

private:
    int descriptor;
};

inline constexpr std::string_view digits = "0123456789abcdef";
inline constexpr int bitsPerDigit = 4;
inline constexpr int digitsPerKey = 8;
inline constexpr std::uint32_t signBit = 0x8000'0000U;
inline constexpr const char* spareLinksDirectory = "spare-links";

inline std::uint32_t orderPreservingKey(int value) {
    return static_cast<std::uint32_t>(value) ^ signBit;
}

inline int valueOf(std::uint32_t key) {
    return static_cast<int>(key ^ signBit);
}

inline std::string leafName(char lastDigit, std::size_t generation) {
    return std::string{lastDigit} + '.' + std::to_string(generation);
}

inline nlink_t countLinks(int directory, const std::string& name) {
    struct stat status {};
    if (::fstatat(directory, name.c_str(), &status, AT_SYMLINK_NOFOLLOW) == 0) {
        return status.st_nlink;
    }
    if (errno != ENOENT) {
        throwSystemError("inode_sort could not count the links of a file");
    }
    return 0;
}

class DirectoryTrie {
public:
    DirectoryTrie() : root(AT_FDCWD, directory.name()) {
        if (!root.exists()) {
            throwSystemError("inode_sort misplaced its root directory");
        }
        createDirectory(spareLinksDirectory);
        const long reportedLimit = ::fpathconf(root.get(), _PC_LINK_MAX);
        largestLinkCount = static_cast<nlink_t>(std::max<long>(reportedLimit, _POSIX_LINK_MAX));
    }

    void insert(int value) {
        const std::uint32_t key = orderPreservingKey(value);
        std::string path;
        for (int level = 0; level < digitsPerKey - 1; ++level) {
            path += digitAt(key, level);
            createDirectory(path);
            path += '/';
        }

        const char lastDigit = digitAt(key, digitsPerKey - 1);
        for (std::size_t generation = 0;; ++generation) {
            const std::string leaf = path + leafName(lastDigit, generation);
            const nlink_t linkCount = countLinks(root.get(), leaf);
            if (linkCount == 0) {
                createEmptyFile(leaf);
                return;
            }
            if (linkCount < largestLinkCount) {
                addLink(leaf);
                return;
            }
        }
    }

    std::vector<int> valuesInOrder(std::size_t expectedCount) const {
        std::vector<int> values;
        values.reserve(expectedCount);
        visit(root.get(), 0, 0, values);
        if (values.size() != expectedCount) {
            throw std::runtime_error("inode_sort: the filesystem returned a different number of elements than it was lent");
        }
        return values;
    }

private:
    static char digitAt(std::uint32_t key, int level) {
        const int shift = bitsPerDigit * (digitsPerKey - 1 - level);
        return digits[(key >> shift) & 0xFU];
    }

    void createDirectory(const std::string& path) {
        if (::mkdirat(root.get(), path.c_str(), S_IRWXU) == -1 && errno != EEXIST) {
            throwSystemError("inode_sort could not allocate a directory, which is its memory");
        }
    }

    void createEmptyFile(const std::string& path) {
        if (::mknodat(root.get(), path.c_str(), S_IFREG | S_IRUSR | S_IWUSR, 0) == -1) {
            throwSystemError("inode_sort could not store an element in a file with nothing in it");
        }
    }

    void addLink(const std::string& path) {
        const std::string spareLink = std::string{spareLinksDirectory} + '/' + std::to_string(spareLinkCount++);
        if (::linkat(root.get(), path.c_str(), root.get(), spareLink.c_str(), 0) == -1) {
            throwSystemError("inode_sort could not count to the next duplicate");
        }
    }

    // Probing names in digit order avoids readdir, whose order is unspecified.
    static void visit(int parent, int level, std::uint32_t prefix, std::vector<int>& values) {
        for (std::uint32_t digit = 0; digit < digits.size(); ++digit) {
            const std::uint32_t extendedPrefix = (prefix << bitsPerDigit) | digit;
            if (level == digitsPerKey - 1) {
                appendDuplicates(parent, digits[digit], valueOf(extendedPrefix), values);
                continue;
            }
            const char name[] = {digits[digit], '\0'};
            const DirectoryDescriptor child{parent, name};
            if (child.exists()) {
                visit(child.get(), level + 1, extendedPrefix, values);
            }
        }
    }

    static void appendDuplicates(int parent, char lastDigit, int value, std::vector<int>& values) {
        for (std::size_t generation = 0;; ++generation) {
            const nlink_t linkCount = countLinks(parent, leafName(lastDigit, generation));
            if (linkCount == 0) {
                return;
            }
            values.insert(values.end(), linkCount, value);
        }
    }

    TemporaryDirectory directory;
    DirectoryDescriptor root;
    nlink_t largestLinkCount = 0;
    std::size_t spareLinkCount = 0;
};

}

inline void inode_sort(std::span<int> values) {
    inode_sort_details::DirectoryTrie trie;
    for (const int value : values) {
        trie.insert(value);
    }
    std::ranges::copy(trie.valuesInOrder(values.size()), values.begin());
}

}
