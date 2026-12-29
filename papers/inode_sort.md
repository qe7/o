# inode_sort: Sorting in Zero Bytes of File Content

**The O(no) Research Group**

## Abstract

We present inode_sort, a sorting algorithm that stores its entire input in files, all of which are empty. Values are encoded in directory names and multiplicities in hard link counts. At no point does any file contain anything. 4,096 random integers are sorted in a median of 494 ms, using a storage engine already present on most computers.

## Introduction

The literature distinguishes internal sorting, in which data resides in memory, from external sorting, in which it resides in files. inode_sort is neither. The data is adjacent to the files. `du --apparent-size` attributes no content to any of them, and yet the integers can be recovered, which raises questions about where they were.

## Method

Flipping the sign bit of an `int` gives an unsigned key whose order matches the order of the original values. The key is written as eight hexadecimal digits. The first seven name nested directories, and the eighth names an empty regular file in the innermost one. The result is a 16-way trie [1] in which the pointers are maintained by the kernel.

A repeated value needs no new file. It becomes another hard link to the existing one, placed in a separate directory of spare links, and the kernel increments `st_nlink`. Filesystems limit how many links an inode may have, so the limit is obtained from `fpathconf`. When a file reaches it, a new generation of that file is started beside it. On tmpfs, the C library reports a cautious limit of 127.

The sorted order is read by depth-first traversal. The order of `readdir` is unspecified, and sorting its output would be cheating, so the algorithm never lists a directory. It instead tries each name from `0` to `f` in turn and notes which ones exist. Each file found yields its value as many times as it has links.

## Complexity

For *n* integers of *w* = 8 digits and link limit *L*, insertion performs O(w) system calls per element, plus one for each full generation it has to walk past. Traversal probes 16 names in each of at most 7n + 1 trie directories. The total is O(nw + n²/L) system calls. The quadratic term appears only when one value is repeated many more than *L* times.

For fixed-width integers with bounded repetition this is O(n), making inode_sort a linear-time sort. It uses O(nw) inodes and O(0) bytes of file content.

## Results

Measured on an Intel Core i7-9700K with the temporary directory on tmpfs, compiled with `-O3`. Each figure is the median wall-clock time of five calls, including the removal of the directory tree, on a desktop that was in use at the time.

| Elements | Distribution | Time |
|---:|:---|---:|
| 1,000 | all of `int` | 144.1 ms |
| 4,096 | all of `int` | 494.4 ms |
| 20,000 | all of `int` | 2,473.6 ms |
| 4,096 | −3 to 3 | 38.8 ms |
| 4,096 | one value | 85.3 ms |
| 20,000 | one value | 1,309.8 ms |

From 4,096 to 20,000 elements, random input scales by a factor of 5.0 for 4.9 times the elements, as the linear bound suggests. A single repeated value scales by 15.4, as the quadratic term insists.

## Limitations

The algorithm can run out of inodes on a disk that is otherwise empty. This produces the message "No space left on device", which is accurate in a sense the user may not appreciate. An exception is thrown and the input is left as it was.

All measurements were made on tmpfs. We expect a filesystem backed by physical storage to be slower, and did not ask one.

## Ethics Statement

All work takes place in a private temporary directory, which is removed afterwards, including after failure. No existing file is opened, renamed or linked to. Directories are intended for organising things, and ours are extremely well organised.

## References

1. E. Fredkin. "Trie Memory." *Communications of the ACM*, 3(9):490–499, 1960.
2. *inode(7)*. Linux man-pages project.
3. *link(2)*. Linux man-pages project.
4. *readdir(3)*. Linux man-pages project.
5. The O(no) Research Group. "Storing the Remaining Data in the Timestamps." Rejected; reviewers could not find the attachment, which was empty.
