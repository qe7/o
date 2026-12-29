# Segfault Sort: Comparison Sorting by Memory Protection Violation

The O(no) Research Group

## Abstract

We present `segfault_sort`, an in-place sort in which every swap is performed inside a `SIGSEGV` handler. The sorting loop contains no swap and no branch on the outcome of a comparison. It converts each comparison into a memory address, reads it, and continues if permitted. The number of segmentation faults equals the number of inversions in the input, which makes disorder observable to the operating system for the first time.

## Introduction

A segmentation fault is traditionally reported when a program has done something wrong. Two adjacent elements in descending order are also something wrong. Conventional sorts nevertheless handle this condition privately, without informing the kernel. We consider this a failure of reporting and correct it.

## Method

Two adjacent pages are mapped. The first is readable. The second is `PROT_NONE` and exists only to be refused.

The loop holds a position and compares the elements on either side of it. The result, 0 or 1, is multiplied by the page size and added to the address of the first page, and one byte is read from there through a `volatile` pointer. If the elements are in order, the read succeeds and the position advances. If not, the memory management unit raises an objection.

The handler checks `si_code` and `si_addr` to confirm that the fault came from the forbidden page. It then swaps the two elements, moves the position back by one, and leaves by `siglongjmp`. The loop resumes from the new position. This is gnome sort [1], with the gnome's backward step reassigned to signal delivery.

Faults on any other address belong to somebody else. They are passed to the previously installed handler, with its signal mask, or to the default action, so that programs which were going to crash still do. The previous action and the thread's signal mask are restored on return. Signal actions are shared by the whole process, so concurrent calls take turns behind a mutex.

## Complexity

For *n* elements and *I* inversions, the algorithm takes exactly *I* faults and O(*n* + *I*) time. This is O(*n*) for sorted input and O(*n*²) in the worst case, where *I* = *n*(*n* − 1)/2. Extra space is O(1), or two pages, one of which cannot be used.

In the fault model, where only crashes are counted, sorted input is processed in O(0).

## Results

Medians of 11 runs with `std::chrono::steady_clock`, compiled with g++ 16.2.1 at `-O2`, on an Intel Core i7-9700K running Linux 7.3.8. The machine was also busy with other work, which should be read as noise in our disfavour. Faults were counted in the handler of an instrumented copy.

| Input | *n* | Inversions | Segmentation faults | Time |
|---|---:|---:|---:|---:|
| Sorted | 1000 | 0 | 0 | 0.005 ms |
| Random | 1000 | 250,257 | 250,257 | 168 ms |
| Reversed | 1000 | 499,500 | 499,500 | 361 ms |
| Reversed | 2000 | 1,999,000 | 1,999,000 | 1353 ms |

The cost is roughly 0.7 microseconds per fault. The random case therefore crashes about 1.5 million times per second, which we believe compares well with commercial software.

## Limitations

The handler is process-wide for the duration of the sort. If another thread replaces the `SIGSEGV` action in the meantime, correctness is lost, although so is that thread's claim to the moral high ground. Debuggers stop at every fault by default, and stepping through a sort of 1000 reversed elements requires patience. AddressSanitizer runs the algorithm correctly but slowly enough to suggest reluctance.

The handler relies on `siglongjmp` leaving a synchronously raised signal. This is safe here because the interrupted instruction is a single load that we wrote ourselves, and not a library function in the middle of something [2].

## Ethics Statement

No memory was accessed without permission. Access was requested, permission was denied, and the denial was respected on every occasion. The forbidden page was allocated by the authors for this purpose and has no contents that could have been disclosed. We do not accept that causing half a million segmentation faults is irresponsible when all of them were handled, a standard many production systems have yet to reach.

## References

1. H. Sarbazi-Azad. "Stupid Sort: A new sorting algorithm." *Computing Science Department Newsletter* 599, University of Glasgow, 2000.
2. *signal-safety(7)*, Linux man-pages project.
3. *sigaction(2)* and *mprotect(2)*, Linux man-pages project.
4. A. W. Appel and K. Li. "Virtual Memory Primitives for User Programs." *ASPLOS IV*, 1991.
5. The O(no) Research Group. "It Is Only a Crash If You Stop." Rejected by the kernel, returned with `SEGV_ACCERR`.
