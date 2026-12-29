# O(no)

Sorting algorithms that are technically correct.

This library provides twelve peer-reviewed\* sorting algorithms for modern C++. Every one sorts every array of `int`, including the empty one, the one full of duplicates and the one containing `INT_MIN`. None should be used.

```cpp
#include "o/segfault_sort.hpp"

std::vector<int> values{5, 3, 9, 1};
o::segfault_sort(values);
```

<sub>\* The peers were the other algorithms.</sub>

## Algorithms

| Algorithm | How it works | Complexity | Real complexity |
|---|---|---|---|
| [`bureaucracy_sort`](papers/bureaucracy_sort.md) | Every swap requires Form 27-B stroke 11 and three signatures. | O(n² business days) | O(n²) |
| [`compiler_sort`](papers/compiler_sort.md) | Writes your array into a template metaprogram and has the type system sort it. | O(coffee) | O(n²) template arguments |
| [`consultant_sort`](papers/consultant_sort.md) | Calls `std::sort`, which you already had. Sends an invoice. | O(billable) | O(n log n) |
| [`exception_sort`](papers/exception_sort.md) | Raises exactly 148n + 81 exceptions, 81 of them when there is nothing to sort. | O(catch) | O(n) |
| [`git_sort`](papers/git_sort.md) | Commits every integer on a falsified date, then asks `git log` what happened. | O(history) | O(n log n) |
| [`inode_sort`](papers/inode_sort.md) | Stores your data in the names and link counts of empty files. Uses zero bytes and may run out of disk. | O(no space left on device) | O(n) system calls, unless one value repeats a great deal |
| [`linker_sort`](papers/linker_sort.md) | Gives every element its own section and lets `ld` lay them out. Already sorted input is the worst case. | O(undefined reference) | O(n²) at worst |
| [`mutually_assured_sort`](papers/mutually_assured_sort.md) | One thread per element, one mutex, and a peak parallelism of one. | O(ego) | O(n³) at worst |
| [`oom_sort`](papers/oom_sort.md) | Forks a child per element and records the order in which they run out of memory. | O(RAM) | O(n) forks, then merging |
| [`printf_sort`](papers/printf_sort.md) | Performs every swap with `%n`. Nothing is printed. | O(%n) | O(n²) |
| [`segfault_sort`](papers/segfault_sort.md) | Reports each out-of-order pair to the kernel as a segmentation fault. The handler does the sorting. | O(SIGSEGV) | O(n²) |
| [`signal_sort`](papers/signal_sort.md) | Sends itself every element as a real-time signal and lets the kernel sort the mail. | O(kill) | O(n log n) |

Each algorithm is accompanied by a paper with an ethics statement. We recommend reading the ethics statement.

## Benchmarks

32 random ints, median of 5 runs, on an i7-9700K running Arch Linux, with `/tmp` in memory. Lower is better, in the sense that all of these are worse.

| Algorithm | Microseconds | Relative to `std::sort` |
|---|---:|---:|
| `std::sort` | 0.09 | 1x |
| `consultant_sort` | 1.1 | 12x |
| `bureaucracy_sort` | 5.5 | 62x |
| `printf_sort` | 49.7 | 562x |
| `segfault_sort` | 153.6 | 1,738x |
| `signal_sort` | 171.7 | 1,943x |
| `linker_sort` | 2,614.8 | 29,594x |
| `mutually_assured_sort` | 2,790.1 | 31,578x |
| `git_sort` | 3,729.5 | 42,211x |
| `inode_sort` | 4,040.8 | 45,734x |
| `exception_sort` | 5,383.5 | 60,932x |
| `oom_sort` | 47,523.9 | 537,884x |
| `compiler_sort` | 74,167.8 | 839,444x |

`compiler_sort` performs no comparisons at runtime, which we consider the more important figure.

## Professional services

`o::engageConsultants` returns the full deliverable. For `{5, 3, 9, 1, 1, 7, -2, 8}`:

```text
INVOICE
Item                                                          Quantity    Unit price            Amount
Discovery workshop (what is a list, and who owns it)                 1      4,800.00          4,800.00
Stakeholder alignment, one-to-one, per element                       8         85.00            680.00
Licence for std::sort (already installed at client site)             1     12,500.00         12,500.00
Change request, per element moved                                    7        140.00            980.00
Executive summary of this invoice                                    1        950.00            950.00
Expenses (rail, one sandwich, a second sandwich)                     1        312.40            312.40
Total due                                                                                    20,222.40

Payment is due before the array is next modified.
```

The public sector alternative, `o::sortThroughProperChannels`, sorts the same eight integers with 15 forms, 31 rejections and 726 business days.

## Building

The library is header-only. Add `include/` to your include path and reconsider.

```sh
cmake -B build
cmake --build build
ctest --test-dir build
./build/benchmark
```

Requires Linux, CMake 3.25 and a C++23 compiler. `git_sort` requires `git` at runtime, `linker_sort` requires binutils, and `compiler_sort` requires a compiler, which it will use without asking.

## Safety

These algorithms abuse the operating system responsibly:

- `oom_sort` gives each child its own small memory limit and never touches the memory. Your system's OOM killer is not involved.
- `git_sort` works only in a temporary repository and ignores your git configuration.
- `segfault_sort` takes over `SIGSEGV` for the duration of the sort and then puts it back. Crashes that are not its own are forwarded to whoever was expecting them.
- `exception_sort` will terminate your program if memory runs out while it is throwing. This is the only honest response.
- Killing the process halfway through `git_sort`, `inode_sort`, `compiler_sort` or `linker_sort` leaves a directory in `/tmp`, as a memorial.

## Frequently asked questions

**Is it stable?**
The output is.

**Which one should I use?**
`consultant_sort` is the fastest at scale. It will tell you so.

**Why?**
See the ethics statements.

## License

[MIT](LICENSE). The software is provided "as is", which in this case is a warning.
