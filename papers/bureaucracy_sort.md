# Bureaucracy Sort: Adjacent Transposition Subject to Prior Written Approval

*The O(no) Research Group*

## Abstract

Exchange sorts move elements without asking anyone. We present Bureaucracy Sort, in which no two elements change places until a Form 27-B stroke 11 has been completed, circulated and countersigned by three other elements of the same array. One of the three is always on leave. The algorithm is deterministic, provably terminates, and sorts 5,000 random integers in 227 milliseconds or 1.09 million working years, depending on which clock is consulted.

## Introduction

Bubble sort has been criticised for its running time [1]. We consider this unfair to its more serious defect, which is that it keeps no records. After a conventional exchange there is no way to establish who authorised it, on what grounds, or in what ink. Weber [2] identified written files as a foundation of modern administration in 1922, and sorting has had ample time to respond.

## Method

An inspector walks the array from left to right. A pair already in order requires no action. A pair out of order files Form 27-B stroke 11 (Application for the Transposition of Two Adjacent Elements, Not for Use by Triplets).

Four elements other than the applicants are appointed, starting from a position derived from the form's serial number: three officials and a deputy. An official's value modulo five decides what they object to: the ink, a missing Annex C, the staple, the tense of the date, or, in one residue class, nothing. The official on leave rotates by serial number. Their absence is discovered on arrival, and the form goes to the deputy, whose authority covers one submission only.

A rejection voids all signatures so far. The applicants correct the fault named in the letter, and only that fault, then resubmit from the beginning.

Arrays of fewer than six elements cannot staff the panel. Vacancies are filled by external contractors, who always ask for Annex C.

Approval is a move-only object that only the Secretariat can construct and that the swap consumes. The type system therefore enforces what a memorandum could not.

**Termination.** A corrected fault stays corrected, and three signatories hold at most three distinct grievances, so a form is rejected at most three times. Each approved swap of an inverted adjacent pair removes exactly one inversion, and there are at most n(n-1)/2 of them. The process ends, although nobody involved is told.

## Complexity

The number of forms equals the number of inversions. Each form costs O(1): at most four submissions of at most three signatures. The method is therefore O(n²) in the worst and average case, O(n) on sorted input, and uses O(1) additional memory, the filing cabinet being simulated. In business days it is also O(n²), but the constant is on leave.

## Results

We used an Intel Core i7-9700K with g++ 16.2.1 at -O3. Inputs were uniform over all of `int`; times are medians of 11 runs. Counts come from the report returned by `sortThroughProperChannels`.

| Quantity | n = 1,000 | n = 5,000 |
|---|---:|---:|
| Forms filed | 241,956 | 6,281,572 |
| Rejections | 478,537 | 12,250,146 |
| Signatures collected | 1,133,000 | 29,286,514 |
| Signatures later voided | 407,132 | 10,441,798 |
| Business days | 11,011,608 | 282,927,122 |
| Wall time | 7.9 ms | 227 ms |

The average form is rejected 1.95 times at n = 5,000. A reversed array of 5,000 elements took 345 ms. The two-element array {2, 1} required one form, one rejection, three contractors and 26 business days.

## Limitations

The business days are counted and never waited for. This is the principal way in which the simulation flatters its subject. Officials also decide without reading the form's merits, since the inspector has already established them; we could not determine whether this is a limitation or a finding.

## Ethics Statement

No element was denied a swap to which it was entitled. Some were asked for Annex C, which declares that Annexes A and B do not exist, and we maintain that this was in the guidance. Elements serving as officials were not paid. Contractors were, and we would prefer to answer questions about that in writing.

## References

1. D. E. Knuth. *The Art of Computer Programming, Volume 3: Sorting and Searching*, 2nd ed., section 5.2.2. Addison-Wesley, 1998.
2. M. Weber. *Wirtschaft und Gesellschaft*. Mohr, 1922.
3. C. N. Parkinson. "Parkinson's Law." *The Economist*, 19 November 1955.
4. Office of Adjacent Affairs. *Guidance on Completing Form 27-B stroke 11*, volume 9 of 4. Out of print pending approval to print.
