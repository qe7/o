# linker_sort: Delegating Order to the Final Stage of the Build

The O(no) Research Group

## Abstract

A linker decides where things go. Sorting is the problem of deciding where things go. We remove the duplication. Each array element is assembled into a section of its own, named after its value, and GNU `ld` is instructed to lay the sections out by name. The resulting image is the sorted array, with no headers, no symbols and no code.

## Introduction

Most programs that sort have already been linked, and so have paid for an ordering engine and then neglected to use it. GNU `ld` has a documented facility, `SORT_BY_NAME`, that places input sections in ascending order of name. The manual presents it as a layout feature. We were unable to find a passage forbidding other uses.

## Method

1. **Keys.** Section names are compared as text, and text has poor opinions on negative numbers. The sign bit of each element is flipped, which maps `int` order onto unsigned order, and the result is printed as eight hexadecimal digits. The value -1 becomes `.element.7fffffff`. At a fixed width, alphabetical order and numerical order agree.
2. **Assembly.** Every element becomes one section containing one `.4byte` directive. Elements appear in their original, unsorted order.
3. **Duplicates.** The assembler normally merges sections that share a name. Each section therefore carries a `unique` identifier, so equal elements stay separate and are linked individually.
4. **Linking.** The linker script collects `*(SORT_BY_NAME(.element.*))` into a single output section and discards everything else. `--oformat=binary` omits the ELF container.
5. **Retrieval.** The output must be exactly four bytes per element. It is then copied over the input.

The host process compares no elements. `as` and `ld` are started with `fork` and `execvp`, without a shell, and are limited to 2 GiB of address space each.

## Complexity

The host writes the assembly and reads the image in O(n). We did not time the assembler and linker separately. On random input the total running time grew modestly faster than linearly. On input that was already sorted, doubling the array roughly quadrupled the time at the larger sizes, consistent with insertion into a search tree that nobody balances. We therefore state the bound as O(n²) name comparisons in the worst case, the worst case being that there was nothing to do.

Expressed in the usual build-system units, the complexity is O(1) links.

## Results

We report the median of five calls, including all process creation and file access. Measurements used an Intel Core i7-9700K and GNU Binutils 2.47, on a desktop with other work in progress.

| Elements | Random input | Already sorted |
|---:|---:|---:|
| 1 | 0.003 s | 0.002 s |
| 1024 | 0.008 s | 0.011 s |
| 2048 | 0.013 s | 0.025 s |
| 4096 | 0.032 s | 0.068 s |
| 8192 | 0.080 s | 0.234 s |
| 16384 | 0.139 s | 0.884 s |

In an earlier session with three calls per size, 65536 random elements took 1.14 s. The same number of sorted elements took 58.8 s. We recommend shuffling sorted arrays before sorting them.

## Limitations

The method requires the GNU assembler and GNU `ld`, and an `int` of 32 bits. Other linkers may lack binary output, so `ld.bfd` is tried before `ld`. If the host process is killed during a sort, its temporary directory remains. A host that ignores `SIGCHLD` will receive an exception instead of a sorted array, since it has asked not to be told how its children are doing. The algorithm does not support link-time optimisation, there being nothing left to optimise.

## Ethics Statement

No undefined symbols were created. The linker was used strictly in accordance with its manual, and we consider any discomfort on the reader's part to be a matter between the reader and the manual. Discarded sections were empty at the time.

## References

1. Free Software Foundation, *The GNU Linker*, "Input Section Wildcard Patterns".
2. Free Software Foundation, *Using as*, entry for the `.section` directive.
3. J. R. Levine, *Linkers and Loaders*, Morgan Kaufmann, 1999.
4. The O(no) Research Group, "Undefined Reference to `std::sort`", unresolved.
