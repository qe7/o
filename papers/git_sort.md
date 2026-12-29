# git_sort: Version Control as a Priority Queue

**The O(no) Research Group**

## Abstract

`git log` shows commits in reverse chronological order. We observe that any system which displays things in order must first have put them in order, and that this work can be claimed by whoever supplied the dates. We present git_sort, which commits each integer to a throwaway repository at a moment derived from its value and then asks what happened. 20,000 integers are sorted in a median of 450 ms, with a complete audit trail that is immediately destroyed.

## Introduction

Sorting algorithms traditionally discard their history. After a quicksort there is no record of who moved an element, or on what date. git_sort provides one commit per element, each with a message, an author and a hash. That nobody reads the messages is consistent with industrial practice.

## Method

An integer *v* is assigned the timestamp *v* + 2³¹, in seconds since 1970. This maps the range of `int` onto 0 through 4,294,967,295, so the smallest integer occurs on 1 January 1970 and the largest on 7 February 2106. Git stores these dates without comment.

The obvious design, a branch with one commit per element, does not work. Git discovers a parent only by visiting its child, so a chain is listed in chain order whatever its dates say. We confirmed this with commits dated 3, 1 and 2, which git listed as 2, 1, 3. The commits must therefore be unrelated. Every element becomes a root commit with no parent, no files and no future.

The commits are written as one `git fast-import` stream, which resets the branch before each commit so that the next one starts again from nothing. Each message contains the element's ordinal, since two otherwise identical commits would have the same hash and duplicates would be lost to deduplication. The commit names are recovered from an exported marks file and passed to `git log --stdin --reverse --format=%ct`. Subtracting 2³¹ from each line recovers the elements. The array is only overwritten once every commit is accounted for.

## Complexity

Git keeps the starting commits ordered by date using comparisons, so the bound is O(n log n) time and O(n) disk, plus one SHA-1 per element. This is asymptotically optimal for a comparison sort, a fact we find as uncomfortable as the reader does. In terms of processes, the algorithm is O(1): three are started directly, regardless of n.

The complexity in terms of history is O(n) alternate timelines, all of them abandoned.

## Results

Measured on an Intel Core i7-9700K with git 2.56.1 and the temporary directory on tmpfs, compiled with `-O3`. Each figure is the median wall-clock time of five calls on uniformly random integers, on a desktop that was in use at the time.

| Elements | Time |
|---:|---:|
| 8 | 7.5 ms |
| 1,000 | 27.4 ms |
| 20,000 | 450.0 ms |
| 100,000 | 2,404.7 ms |

With 20,000 elements drawn from only seven distinct values, the median was 397.6 ms.

## Limitations

git must be installed. We consider this a mild requirement, comparable to requiring a comparator. A host that ignores `SIGCHLD` will receive an exception instead of a sorted array, since it has asked not to be told how its children are doing.

Integers wider than about 63 bits would need dates beyond those git is willing to discuss. The sort is ascending only because of `--reverse`; without it, the most recent integer comes first.

The order of equal elements is whatever git prefers. Since equal integers are indistinguishable, we decline to investigate.

## Ethics Statement

All commits are attributed to a fictitious committer at a reserved domain that cannot receive mail. The user's own identity, configuration, hooks and repositories are not consulted: inherited `GIT_*` variables are removed, global and system configuration are replaced by `/dev/null`, and the repository is created without templates. No contribution graph was improved by this research.

We are aware that the dates are falsified. They are falsified consistently, and in a monotonic manner.

## References

1. Git Project. *git-log(1)*, section "Commit Ordering". Git Manual.
2. Git Project. *git-fast-import(1)*. Git Manual.
3. S. Chacon and B. Straub. *Pro Git*, 2nd edition. Apress, 2014.
4. The O(no) Research Group. "Squashing Considered Lossy." Withdrawn; the branch was force-pushed.
