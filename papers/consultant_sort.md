# Consultant Sort: Value-Led Ordering in O(n log n)

*The O(no) Research Group*

## Abstract

We present Consultant Sort, which runs in O(n log n) time in the worst case. It does this by calling `std::sort`, which the client already owned, and issuing an invoice. We draw the reader's attention to the bound, which is optimal for comparison sorting, and which other contributions to this collection are welcome to cite.

## Introduction

It is well established that comparison sorting requires Ω(n log n) comparisons in the worst case [1]. Consultant Sort attains this bound. We mention it here because it is the introduction, and shall mention it again where appropriate.

Prior work asks how an array may be sorted. We ask what the array is prepared to pay. The client typically has a working sort, a compiler that ships it, and no document stating that it was the right choice. Only the third is a gap in the market.

## Method

An engagement has four stages.

1. **Due diligence.** The input is copied and its inversions are counted by a bottom-up merge sort. We also record the longest run already in order, termed the core competency, and the number of positions whose value will change.
2. **Recommendation.** One of five recommendations is chosen from the findings. A sorted array is advised to change nothing, under supervision. A strictly descending one is advised to undertake a strategic reversal.
3. **Invoicing.** Seven items are priced in integer cents with checked arithmetic. If the total would overflow 64 bits, the engagement throws before touching the client's data.
4. **Delivery.** `std::sort` is called.

An attentive reader will notice that the first stage produces a fully sorted copy of the array. This copy is consulted, discarded, and not mentioned to the client. Correctness of the result follows from [2], which we did not write but have licensed to the client.

The plain call `consultant_sort` performs the whole engagement and returns nothing. `engageConsultants` performs the same work and returns the deliverable.

## Complexity

The C++ standard requires `std::sort` to perform O(n log n) comparisons [2], as achieved by introspective sort [3]. Due diligence is Θ(n log n) time and Θ(n) memory. The total is O(n log n). We have checked this several times, for pleasure.

The invoice is O(n). The fee per comparison therefore tends to zero as n grows, which we describe to clients as a volume discount.

## Results

We used an Intel Core i7-9700K with g++ 16.2.1 at -O3. Inputs were uniform over all of `int`; times are medians of 11 runs.

| Quantity | n = 1,000 | n = 1,000,000 |
|---|---:|---:|
| Full engagement | 0.063 ms | 144 ms |
| `std::sort` alone | 0.020 ms | 60 ms |
| Inversions found | 249,562 | 250,036,633,202 |
| Elements moved | 999 | 1,000,000 |
| Total due | 243,422.40 | 225,018,562.40 |

At one million elements the client could have had the same result in 42% of the time. The remaining 58% is the value added.

An array that is already sorted incurs no change requests, but is charged 6,000.00 for written reassurance. For three elements this makes sorted input (24,817.40) dearer than reversed input (19,097.40). An empty array owes 24,562.40.

## Limitations

The method depends on the client not reading the documentation of `<algorithm>`. The amounts have no currency, as the workshop on that question is quoted separately.

## Ethics Statement

Every line of the invoice corresponds to something that occurred, with the exception of the workshop, the alignment meetings, the rail travel and both sandwiches. Selling a client a licence for software already on their machine is sometimes portrayed as improper. We consider it continuity. The authors declare a financial interest in all conclusions.

## References

1. D. E. Knuth. *The Art of Computer Programming, Volume 3: Sorting and Searching*, 2nd ed. Addison-Wesley, 1998.
2. ISO/IEC 14882:2024. *Programming languages: C++*, clause [sort].
3. D. R. Musser. "Introspective Sorting and Selection Algorithms." *Software: Practice and Experience* 27(8), 983-993, 1997.
4. The O(no) Research Group. *Our Bound: A Retrospective*. Internal slide deck, 140 slides, one of them the bound.
