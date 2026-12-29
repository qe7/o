# compiler_sort: Sorting as a Property of the Type

The O(no) Research Group

## Abstract

Sorting is traditionally performed by a program. We move it one stage earlier and have it performed by the program's compiler. The input array is written into a C++ source file as template arguments, a merge sort made of partial specialisations orders it during compilation, and the resulting executable prints an answer it has never had to compute. The executable runs in constant comparisons, namely none.

## Introduction

Compile-time computation is recommended for values that are known in advance. Runtime input is not known in advance, which has discouraged its use here. We observe that any runtime is somebody else's compile time, provided a compiler is installed.

## Method

1. A source file is written to a private temporary directory. Each element becomes a one-element type, `Run<value>`. The smallest `int` has no literal in C++ and is spelled `(-2147483647 - 1)`, as is customary.
2. `Merge` compares the heads of two runs in a `bool` template argument. Partial specialisation on that argument chooses which head moves to the output. No `constexpr` function is involved, as that would amount to running code.
3. `Sort` merges neighbouring runs in rounds until a single type remains. That type is the sorted array.
4. `g++` compiles the file, or `c++` or `clang++` where it is absent. The template depth limit is raised to 4n + 128, because the default assumes a reasonable programmer.
5. The executable writes the array's bytes to a file, which is read back after its length has been checked.

Processes are started with `fork` and `execvp`, without a shell. Each is limited to 2 GiB of address space.

## Complexity

The type-level merge sort performs O(n log n) comparisons, which is optimal. Each merge step also instantiates a class whose argument list contains every element involved, so the compiler handles Θ(n²) template arguments. Instantiations nest O(n) deep. The generated program is O(n), and is the only part a conventional profiler would show.

At runtime the complexity of the sort itself is O(0).

## Results

We report the median of five calls on uniformly random `int` values, with the peak resident memory of the largest child process. Measurements used an Intel Core i7-9700K and GCC 16.2.1, on a desktop that was busy with other research at the time.

| Elements | Time | Peak compiler memory |
|---:|---:|---:|
| 64 | 0.13 s | 44 MiB |
| 128 | 0.22 s | 61 MiB |
| 256 | 0.52 s | 115 MiB |
| 512 | 1.25 s | 312 MiB |
| 1024 | 5.08 s | 1064 MiB |

At 2048 elements the compiler exhausted its 2 GiB allowance and reported this in its own words, which the thrown exception quotes. The array was left as it was.

## Limitations

A compiler must be present on the machine doing the sorting. The temporary directory must permit execution. Arrays beyond roughly a thousand elements require more memory than we are prepared to grant. If the host process is killed during a sort, the temporary directory survives it. A host that ignores `SIGCHLD` will receive an exception instead of a sorted array, since it has asked not to be told how its children are doing.

The executable is discarded after one use. Callers who often sort the same array may wish to keep it.

## Ethics Statement

The compiler was asked to do nothing outside its documented behaviour. We are aware that template argument lists of this length can produce distressing diagnostics, and for this reason only the first 2000 bytes are passed to the caller. Energy was consumed, but we note that it was consumed at compile time, which is widely held not to count.

## References

1. ISO/IEC 14882:2017, *Programming languages: C++*, subclause [temp.class.spec], "Class template partial specializations".
2. T. L. Veldhuizen, "C++ Templates are Turing Complete", Indiana University, 2003.
3. Free Software Foundation, *Using the GNU Compiler Collection*, "Options Controlling C++ Dialect", entry for `-ftemplate-depth`.
4. The O(no) Research Group, "It Compiled, Therefore It Is Sorted", rejected by the type checker.
