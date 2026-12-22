# Proving a lower bound on unsigned address differences

In #2311, rust_string_vec_zeroed_assert spends several seconds solving a
two-byte non-overlap check. The source is a static string and the destination
a fresh allocation. Rust computes their unsigned absolute distance by
selecting between opposite differences. Free address order for observed
objects (436e1b19d, #2229) makes the solver consider both orders. The
first-bound SMT dump grew from 175 lines at 6fe6edd88 to 1,013 at d6a162dec.
The additional layout work is unnecessary for this check.

For two distinct live, fresh, laid-out bases, each range is disjoint and
cannot wrap. If a is above b, a - b is at least the size of b, including
the case where a is exactly one past b. If a is below b, modular a - b
includes the whole suffix from b to the end of the address space. Thus
either subtraction covers the smaller size. Check both arms of a choice
independently. Require the path to establish existence and reject possible
storage reuse or unknown sizes. Leave signed comparisons to the solver.

## Measurements

Median wall seconds over three interleaved runs on CPU 36 with the Rust
cache warm. Release builds used LLVM 23.1.6, rustc 1.100.0 and Bitwuzla.
All verdicts matched.

| vereda/rust_ test | 6fe6edd88 | d6a162dec | With fold |
| --- | ---: | ---: | ---: |
| string_vec_zeroed_assert | 0.35 | 2.63 | 0.32 |
| string_vec_zeroed | 0.33 | 1.17 | 0.24 |
| vec_push_assert | 0.23 | 0.25 | 0.23 |
| option_unwrap | 0.19 | 0.21 | 0.20 |
| vec_push_i32 | 1.41 | 2.01 | 2.00 |
| heap_assert | 0.33 | 0.37 | 0.37 |
| heap_safe | 0.31 | 0.31 | 0.32 |

Peak RSS fell from 268 to 101 MiB for the assertion and from 235 to
102 MiB for its safe twin. The vec_push_i32 difference remains in #2311.
The 32- and 64-bit layout matrices exercise conditional existence, zero
sizes, both orders and deferred placement. An adjacent-array counterexample
guards against folding above the smaller size.

Follow-up issues: #2311
