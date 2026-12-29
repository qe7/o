# Exception Sort: Ordering by Escalation

The O(no) Research Group

## Abstract

Programmers are advised not to use exceptions for control flow. The advice does not mention sorting. We describe a stable radix sort in which digits are classified by catch clauses, intermediate storage consists of nested exceptions, and values move between piles only by being thrown. No two elements are ever compared. Sorting *n* integers raises exactly 148*n* + 81 exceptions, including when nothing is wrong.

## Introduction

A catch clause accepts any exception whose type is, or derives from, the type it names, and clauses are tried in order [1]. This is an ordered comparison performed by the runtime at considerable expense. We found it unused and have given it work.

## Method

**Severity.** Each 32-bit integer has its sign bit inverted, so that unsigned order matches signed order, and is read as sixteen base-four digits. The digits correspond to four types: `Negligible` derives from `Minor`, which derives from `Serious`, which derives from `Fatal`. Every negligible problem is therefore a kind of fatal problem, a model we believe will be familiar to operations staff. The digit selects which type is thrown, through a table of functions that do not return. Four catch clauses, most derived first, determine where the value goes.

**Piles.** A pile is a single `std::exception_ptr`. To add a value, the top exception is rethrown, and a new one carrying the value is thrown with `std::throw_with_nested` while the first is being handled. Each exception thus contains the one it interrupted. To remove a value, the top is caught and `std::rethrow_if_nested` reveals what lay beneath. At the base of every pile is an exception called `RockBottom`, whose escape is how the unloading loop learns that it has finished.

**Passes.** For each digit, least significant first, all values are unloaded and triaged into four piles. A pile returns values in reverse, so the piles are gathered from most to least severe, which reverses them again. The pass is therefore stable, as least-significant-digit radix sorting requires [2]. After sixteen passes the smallest value is on top and the final unloading writes the array in order.

Unloading holds only one level at a time. Neither the call stack nor the destructors recurse with pile height.

## Complexity

Each pass costs nine raises per element, and loading and final unloading cost two each, giving 16 · 9 + 4 = 148. The 81 is the number of times rock bottom is reached. Time is Θ(*n*) for fixed-width integers and memory is Θ(*n*). The algorithm is asymptotically faster than any comparison sort, a fact of no practical consequence.

## Results

Measured on an Intel Core i7-9700K, GCC 16.2.1, `-O3`, `steady_clock`, median of five runs, on a machine otherwise in use (load average between 17 and 20).

| Elements | Random | Reversed |
|---:|---:|---:|
| 64 | 12.9 ms | 11.6 ms |
| 512 | 86.0 ms | 86.5 ms |
| 2048 | 353 ms | 360 ms |
| 4096 | 709 ms | 731 ms |

Raises were counted by wrapping `__cxa_throw` and `std::rethrow_exception` at link time. For 4096 elements there were 200,704 throws and 405,585 rethrows, a total of 606,289, matching the formula. An empty array raises 81. In the same build, 30,000 elements were sorted with the stack limited to 128 KiB.

## Limitations

The hierarchy is stricter than necessary: four unrelated types would also route the digits. We consider the inheritance a statement of values.

The loops that load the array, count the passes and visit the piles are ordinary `for` loops. We regret all three.

If memory for an exception cannot be obtained, and the runtime's emergency reserve is also exhausted, the C++ runtime calls `std::terminate` [3]. The algorithm cannot report this condition, having used up the mechanism for reporting it.

## Ethics Statement

Every exception raised in this study was caught. Critics have described the method as an abuse of the language, but each construct is used as the standard specifies, and the standard was given ample opportunity to object.

## References

1. ISO/IEC 14882, *Programming Languages: C++*, clause [except.handle].
2. D. E. Knuth. *The Art of Computer Programming, Volume 3: Sorting and Searching*, 2nd ed. Addison-Wesley, 1998. Section 5.2.5.
3. *Itanium C++ ABI: Exception Handling*.
4. The O(no) Research Group. "This Should Never Happen: A Longitudinal Study." Thrown, not published.
