# Printf Sort: In-Place Sorting as a Side Effect of Not Printing Anything

The O(no) Research Group

## Abstract

We present `printf_sort`, a selection sort in which the `printf` family performs every write to the array and supplies the text for every comparison. Elements are compared by formatting them and reading the results in alphabetical order. They are swapped by one `snprintf` call that is given no buffer, produces no output, and is used entirely for its side effects.

## Introduction

The C standard library offers two well-known facilities for programmers: `qsort`, which sorts, and `printf`, which prints. This division of labour has gone unexamined. The `printf` family includes the conversion `%n`, which prints nothing and instead stores the number of characters printed so far through a pointer. A function that can write to memory can sort. That it is usually asked to print is a matter of habit.

Prior work on `%n` comes mainly from the security community [1, 2], which has concentrated on writing to other people's memory. We are not aware of earlier attempts to use it on one's own.

## Method

**Comparison.** Each integer has its sign bit flipped and is formatted with `%08x`. The flip maps `INT_MIN` to `00000000` and `INT_MAX` to `ffffffff`, so the alphabetical order of the strings is the numerical order of the integers. The strings are then compared as text.

**Swap.** `%n` would store a whole `int`, and writing a large value would require printing up to two billion characters. We use `%hhn`, which stores only the low byte of the count. One format string contains eight copies of `%*s%hhn`, one for each byte of the two elements. Each `%*s` prints an empty string padded to a chosen width, advancing the count to the next byte wanted. The count cannot go down, so when the next byte is smaller, printing continues until the count wraps modulo 256.

All eight widths are evaluated before the call begins, so both old values are already in the argument list when the first is overwritten.

**Output.** The call passes a null buffer of size zero, for which `snprintf` is defined to write nothing and report how much it would have written. We check this number for errors and otherwise disregard it.

## Complexity

The algorithm makes *n*(*n* − 1)/2 comparisons, each requiring two calls to `snprintf`, and at most *n* − 1 swaps of one call each. Time is Θ(*n*²) for every input, and extra space is O(1). A swap emits at most 8 × 255 = 2040 characters of padding, to nobody.

Measured in output, the algorithm is O(0).

## Results

Medians of 11 runs with `std::chrono::steady_clock`, compiled with g++ 16.2.1 at `-O2`, with glibc 2.44, on an Intel Core i7-9700K shared with other work. Swaps and padding were computed by replaying the same selections separately.

| Input | *n* | Swaps | Padding characters | Time |
|---|---:|---:|---:|---:|
| Sorted | 1000 | 0 | 0 | 43 ms |
| Random | 1000 | 995 | 1,014,676 | 40 ms |
| Reversed | 1000 | 500 | 504,179 | 41 ms |
| Random | 2000 | 1998 | 2,061,719 | 170 ms |

Sorting 1000 random integers formats about one megabyte of spaces, none of which were kept. The running time is nearly independent of the input, because it is dominated by comparisons.

## Limitations

The implementation requires four-byte integers and a C library that honours `%n`. Some platforms disable it, citing the literature above. The fortified glibc `printf` rejects `%n` when the format string is in writable memory; ours is a literal, and the sort passes with `_FORTIFY_SOURCE=3`.

If `snprintf` reports failure during a swap, an exception is thrown and the array may be left partly written. We have not observed this.

## Ethics Statement

The authors are aware that `%n` has a reputation. We used it only on memory we were asked to modify, with constant format strings, and in the documented manner. Any resemblance to an exploit is structural. No terminal was written to, and we reject the suggestion that this makes the use of `printf` dishonest: it was asked to format text, it did so, and the text was not needed.

## References

1. scut / team teso. "Exploiting Format String Vulnerabilities." 2001.
2. N. Carlini, A. Barresi, M. Payer, D. Wagner, and T. R. Gross. "Control-Flow Bending: On the Effectiveness of Control-Flow Integrity." *USENIX Security Symposium*, 2015.
3. *printf(3)*, Linux man-pages project.
4. D. E. Knuth. *The Art of Computer Programming, Volume 3: Sorting and Searching*, 2nd ed. Addison-Wesley, 1998.
5. The O(no) Research Group. "       ." Submitted in full; the reviewers received only its length.
