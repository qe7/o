# Signal Sort: Ordering Integers by Writing to Oneself

The O(no) Research Group

## Abstract

We present `signal_sort`, in which a thread sorts an array by sending each element to itself as a POSIX real-time signal and then reading its own mail. The kernel is required to hand over the lowest-numbered pending signal first, and signals of equal number in the order they were sent. This is a stable counting sort, maintained by other people. The method takes about 0.44 seconds to sort 32,768 integers.

## Introduction

Applications commonly sort in user space, although the operating system already contains a priority queue. Real-time signals offer sixteen or more priorities, a 64-bit payload, and an ordering guarantee written into a standard. We could find no prior work using them for this purpose, and did not find that discouraging.

## Method

The sort is a least-significant-digit radix sort with 4-bit digits. The sign bit is inverted so that negative integers come first. For each of eight passes, the calling thread:

1. sends itself every element with `pthread_sigqueue`, using the digit to choose one of sixteen blocked signals;
2. collects them with `sigtimedwait` and a timeout of zero, until all have returned.

Between the two steps the kernel's signal queue holds the sequence being sorted. Each pass is stable because instances of one signal are queued first in, first out [1, 2].

We use `sigtimedwait` in preference to a handler. Both obey the ordering rule, but the rule governs *delivery*. When a handler does not mask the other signals, Linux stacks all the pending handler frames before any of them runs, and the last one delivered runs first. In our experiment, handlers with a full `sa_mask` recorded the correct order in 1000 of 1000 trials, and handlers with an empty mask in 0 of 1000. `sigtimedwait` was correct in 1000 of 1000 and leaves the process's signal dispositions alone.

Signals are directed at the calling thread, so no other thread can receive them. Signals already pending are left unopened by choosing different numbers. If a stranger's signal arrives during the sort, it is recognised by its missing signature, set aside, and forwarded afterwards.

Arrays longer than 1024 elements are halved recursively, and the sorted runs are merged in user space. If `RLIMIT_SIGPENDING` is reached (`EAGAIN`), the thread discards its unread mail and continues with shorter runs. A thread permitted no signals at all receives an exception.

## Complexity

Signal sort makes O(1) passes, which we encourage readers to quote without context.

Sending is constant time. Receiving is not: the kernel searches a linked list for the next matching signal, which costs up to O(r) for r queued signals. With runs of at most r = 1024, the total is O(nr + n log(n/r)) time, at forty system calls per element with glibc 2.44, of which sixteen concern signals and the remainder establish who we are. A single unbounded run would be O(n²). Memory is O(r) in the kernel and O(n) in user space during merging.

## Results

Measured with GCC 16.2.1 at `-O3` on an Intel Core i7-9700K under Linux 7.3.8. Each figure is the median of seven calls on random integers. The machine was busy with unrelated work (load average about 19), so the figures are pessimistic.

| Elements | Time |
|---:|---:|
| 1,024 | 17.5 ms |
| 8,192 | 115 ms |
| 32,768 | 441 ms |

Varying the run length at 16,384 elements shows the linked list at work:

| Longest run | Time |
|---:|---:|
| 256 | 145 ms |
| 1,024 | 222 ms |
| 4,096 | 814 ms |
| 16,384 | 4,233 ms |

The shortest run was the fastest. We retained 1024 because at 256 the merge does more of the sorting, and the paper is not about the merge.

## Limitations

The queue allowance is shared by all processes of one user, so other software can shorten our runs. A stranger's signal sent to this specific thread with `pthread_sigqueue` is forwarded to the process as a whole. Sixteen real-time signals must be free of pending mail. Above 1024 elements, some comparisons occur.

## Ethics Statement

Every signal was sent by a consenting thread to itself. No other process was signalled. It has been suggested that the kernel's queue was not intended for this. The documentation states a limit, and we remained below it.

## References

1. Linux man-pages project. *signal(7)*, section "Real-time signals".
2. IEEE and The Open Group. *POSIX.1-2017 (IEEE Std 1003.1-2017)*, System Interfaces: `sigtimedwait`, `sigqueue`.
3. Linux man-pages project. *pthread_sigqueue(3)*, *getrlimit(2)*.
4. The O(no) Research Group. "Re: Re: Re: 7." Internal correspondence, sender and recipient identical.
