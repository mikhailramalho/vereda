# Integer address tables and object membership

On 98d570955 I compared Release builds on the same host. One probe performed a
symbolic read and address conversion after each of 2,400 stores of integers to
successive constant indices of an array of 64-bit words. The other checked 512
independent unknown selectors against 512 exposed objects. Six paired runs,
alternating order on CPU 10, yielded these medians. User CPU is rounded to
hundredths of a second.

| Probe | User CPU before and after | Peak KiB before and after |
| --- | --- | --- |
| Integer table | 0.36 to 0.02 s | 123858 to 21490 |
| Object membership | 0.81 to 0.01 s | 186660 to 17656 |

An integer table without a direct object base needs only the generic address
search. Cache this fact across longer store chains. A table which gains a
direct base still reconstructs its entries in store order. Distinct mixed
tables only use the direct entries and can skip coverage inference. For
object membership a modular unsigned difference tests each contiguous run
exactly, including in the smaller complement when that complement is sound.

Direct checks at both pointer widths exercise a private gap and both ends of
the ID set, and a base inserted between pure integer entries. The separate
return_address second run completed in 32.8 and 31.4 seconds at 120 MB.

I also tried trimming zero ends of population-count operands before building
an adder tree. With 256 masked or full-width inputs the emitted SMT size and
median CPU were unchanged. LLVM narrowed a wider control before encoding.
That experiment stayed local.

Follow-up issues: none
