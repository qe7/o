# Mutually Assured Sort: Ordering Under Deterrence

The O(no) Research Group

## Abstract

We present a concurrent sorting algorithm in which every element is defended by its own thread and all threads contend for one mutex. The holder inspects a border with its neighbour, swaps if aggrieved, and releases. Hostilities end when every border is proven to be in order. With up to 64 threads available, the algorithm achieves a peak parallelism of one.

## Introduction

Parallel sorting is usually motivated by speed. This assumes that the elements wish to cooperate. We consider the more realistic case in which each element is interested only in its immediate surroundings and is armed.

## Method

An array of *n* values has *n* - 1 borders, each between two adjacent positions. A border is *settled* if its two values are known to be in order. All begin unsettled.

One thread, a *power*, is raised per element, up to 64. Larger arrays are divided into 64 contiguous blocs of nearly equal size. A power is responsible for the borders to the right of its elements. The last element has no such border when it stands alone, and its thread spends the conflict waiting for it to end.

The launching thread holds the mutex during mobilisation, so no power strikes until all have arrived. If a thread cannot be created, the conflict is called off, the powers already raised are joined, and `std::system_error` is thrown.

A power holding the mutex takes its first unsettled border, compares, swaps if required, and marks the border settled. A swap unsettles the borders on either side and is broadcast to everyone, including those it does not concern. A power with no unsettled border must sleep on a condition variable [1, 2]. Without this rule an unfair scheduler could hand the mutex to a contented power indefinitely.

Peace is a count of zero unsettled borders. Since a settled border is in order, and any change to its values unsettles it, a count of zero is a proof that the array is sorted. No power is asked for its word.

## Complexity

Each swap removes exactly one inversion, so *I* inversions require exactly *I* swaps [3]. A swap unsettles at most two borders, which bounds comparisons by (*n* - 1) + 2*I*, at most *n*² - 1. No scheduling decision can exceed this. Each broadcast may also wake all 64 powers, and each scans its own bloc for a grievance, so total work is O(*n*³) in the worst case, spurious wakeups excluded. Extra memory is O(*n*).

The strategic complexity is O(no first use).

## Results

Measured on an Intel Core i7-9700K (8 cores), GCC 16.2.1, `-O3`, `steady_clock`, median of five runs. The machine was in use, with a load average between 17 and 20.

| Elements | Threads | Random | Reversed |
|---:|---:|---:|---:|
| 8 | 8 | 0.31 ms | 0.23 ms |
| 64 | 64 | 15.5 ms | 28.4 ms |
| 256 | 64 | 40.1 ms | 75.1 ms |
| 1024 | 64 | 212 ms | 418 ms |

In an instrumented build, five conflicts over 1024 reversed elements each used 523,776 swaps, as predicted, and between 1,018,956 and 1,027,875 comparisons against a bound of 1,048,575. The threads looked for a grievance under the mutex between 1,147,155 and 1,185,858 times.

ThreadSanitizer reported no data races in three runs of the test suite. The suite also passed five times when confined to a single core, where the algorithm loses none of its parallelism.

## Limitations

Adding cores does not help. We did not expect it to.

If mobilisation fails, the array is returned exactly as it was found, because nobody had yet been permitted to act on it. The caller receives an exception and the original problem.

## Ethics Statement

All threads were joined. The swaps were provoked in every case by a documented inversion, and the authors reject the term "aggression". The thread assigned to the last element was informed in advance that it would have nothing to do.

## References

1. C. A. R. Hoare. "Monitors: An Operating System Structuring Concept." *Communications of the ACM* 17(10), 549-557, 1974.
2. *pthread_cond_wait(3p)*. POSIX Programmer's Manual.
3. D. E. Knuth. *The Art of Computer Programming, Volume 3: Sorting and Searching*, 2nd ed. Addison-Wesley, 1998.
4. The O(no) Research Group. "A Strange Game: Notes on Not Acquiring the Lock." Unpublished, by mutual agreement.
