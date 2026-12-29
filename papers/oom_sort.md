# OOM Sort: Allocation Failure as a Total Order

The O(no) Research Group

## Abstract

We introduce `oom_sort`, which forks one child process per element, gives each child a memory limit derived from its element, and instructs all children to allocate until they cannot. The order in which they run out is the sorted order. Contrary to expectation the algorithm is deterministic, stable, and uses almost no memory. It sorts 128 integers in about 0.3 seconds.

## Introduction

Memory exhaustion is usually treated as a failure. This overlooks that it happens at a definite moment, and that definite moments can be compared. Earlier process-based approaches such as sleep sort [4] let the scheduler decide the result. We let `setrlimit` decide it, since `setrlimit` can count.

## Method

An allowance proportional to a 32-bit value would require more address space than we were comfortable requesting. We therefore perform a least-significant-digit radix sort with 4-bit digits, inverting the sign bit so that negative integers come first. In each of eight passes:

1. The parent forks a child per element. The child reads its current address space size from `/proc/self/statm` and sets `RLIMIT_AS` to that size, plus 256 KiB for each unit of its digit, plus 128 KiB of tolerance for its stack.
2. The parent announces a round over a socket to each survivor. Each survivor requests 256 KiB with `mmap` and reports whether it was granted.
3. The parent reads the reports in input order. A child that was refused is appended to the output, exits, and is reaped.

A child with digit *d* is refused in round *d*, counting from zero. Rounds proceed in lockstep, so scheduling cannot affect the result, and children perishing in the same round are recorded in input order, which makes the pass stable. The next pass begins with new children.

If a refusal comes before the allowance is spent, the machine itself is short of memory. The child reports this distinctly and the sort throws an exception. It does not return a plausible answer.

At most 64 children exist at once. Longer arrays are halved recursively and the sorted halves are merged.

## Complexity

In the number of surviving processes, the algorithm is O(0).

With digits of *b* bits there are 32/*b* passes, each with one fork per element and up to 2^*b* rounds, giving O(n · (32/b) · 2^b) system calls. For b = 4 this is at most 8 forks and 128 allocation requests per element: linear in n, with a constant we prefer to describe as formative. Merging adds O(n log(n/64)) comparisons. Address space granted is at most 64 × 15 × 256 KiB = 240 MiB across all children. None of it is ever touched, so it occupies no physical memory.

## Results

Measured with GCC 16.2.1 at `-O3` on an Intel Core i7-9700K under Linux 7.3.8. Each figure is the median of seven calls on random integers. The machine was busy with unrelated work (load average about 19), so the figures are pessimistic.

| Elements | Children | Time |
|---:|---:|---:|
| 16 | 128 | 34 ms |
| 32 | 256 | 78 ms |
| 64 | 512 | 140 ms |
| 128 | 1,024 | 304 ms |

When the parent was killed in the middle of a sort, 48 children were alive beforehand and none were found 0.3 seconds later.

## Limitations

The algorithm requires `/proc`. Forking copies the parent's page tables, so a parent with a large heap will wait longer for each child. A caller whose own hard address space limit is already tight cannot raise it for the children, and receives an exception. Above 64 elements, some of the ordering is due to merging and not to loss.

## Ethics Statement

The kernel's OOM killer is not involved at any point, and we ask that reviewers stop bringing it up. Every limit applies only to the child that sets it. Each child is reaped promptly by its parent. Children do not outlive the parent (`PR_SET_PDEATHSIG`), which we consider the responsible arrangement. No child is told what the others were given.

## References

1. Linux man-pages project. *getrlimit(2)*, entry for `RLIMIT_AS`.
2. Linux man-pages project. *mmap(2)*, *clone(2)*, *proc_pid_statm(5)*.
3. Linux man-pages project. *PR_SET_PDEATHSIG(2const)*.
4. Anonymous. "Sleep sort." Posted to an internet message board, 2011.
5. The O(no) Research Group. *What to Expect When You Are Expecting ENOMEM*. Unpublished, allocation refused.
