# Constant bits across loop exits

The experiment in [#2325](https://github.com/mikhailramalho/vereda/pull/2325)
found two incremental BMC runs that kept asking if the low bits of a
loop exit could differ. For example, every exit in `bin-suffix-5.c`
is of the form 5 + 8i. A mask of 5 always yields 5. An ordinary extract
already folded a choice of two constants, but stopped at nested choices.

## Rule and limits

For a nested choice, take one constant arm and keep its selected bits.
Follow the other arm only while it is a choice with another constant
arm. Return a constant only if all those projections agree, including
both arms of the last choice. This is sufficient by induction regardless
of the guards. A differing bit, an unknown leaf, two nonconstant arms
or a chain longer than 512 choices leaves the original operation in place.

The iterative limit covers the default 384 BMC bounds while bounding
rescans of growing exit chains. The fold uses LLVM APInt at the original
width, builds no intermediate solver expressions and keeps no cache.
Low masks and unsigned remainder by a power of two already use extract.
Other constant masks use the same traversal. The extract predictor and
the direct nested extract both take this path. The UNSAT learning probe
from #2325 is independent and remains out of this change.

## Measurements

[Four alternating pairs per input](2026-12-21-constant-choice-bits.csv)
compare 85f2a2aba with this patch. Values are medians, with the full
wall range in parentheses. Timings are seconds and instruction counts
are billions of retired user instructions. K is the maximum bound.

| Input | K | Verdict | Wall | Vereda total | Solve | Instructions |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| odd.c | 384 | UNKNOWN | 2.085 (1.832–2.153) → 1.092 (0.931–1.438) | 1.822 → 0.794 | 1.608 → 0.652 | 4.833 → 2.429 |
| bin-suffix-5.c | 384 | UNKNOWN | 2.230 (2.130–2.330) → 0.929 (0.927–1.031) | 1.985 → 0.734 | 1.777 → 0.605 | 5.820 → 2.429 |
| linear_search.c | 64 | FAILED | 0.328 (0.327–0.330) → 0.333 (0.326–0.337) | 0.072 → 0.069 | 0.046 → 0.044 | 0.391 → 0.391 |
| terminator_03-2.i | 96 | UNKNOWN | 0.993 (0.928–1.138) → 0.885 (0.831–0.939) | 0.691 → 0.609 | 0.589 → 0.518 | 1.500 → 1.500 |
| array_4.i | 1025 | SUCCESSFUL | 7.035 (5.834–7.470) → 7.034 (6.733–7.135) | 6.803 → 6.796 | 6.091 → 6.069 | 19.161 → 19.170 |
| exit_bits.c | 129 | SUCCESSFUL | 0.329 (0.328–0.339) → 0.328 (0.230–0.328) | 0.034 → 0.026 | 0.015 → 0.007 | 0.290 → 0.267 |
| exit_bits_symbolic.c | 129 | FAILED | 0.330 (0.329–0.331) → 0.330 (0.327–0.333) | 0.043 → 0.042 | 0.019 → 0.015 | 0.326 → 0.315 |

With `VEREDA_TRACE_QUERIES=1`, `Solver query begin` counts fell from
383 to 192 on each invariant. Median peak memory was unchanged at 51 MB
on odd.c and fell from 51 to 50 MB on bin-suffix-5.c. These two runs
still reach the BMC limit. Replacing `--incremental-bmc` with
`--k-induction` proved each invariant with six queries on both builds
in at most 0.020 s of Vereda time. There is no additional proof here.

The finite safe exit check still proves, and the exit with a fresh
symbol at iteration 87 still produces a counterexample. A separate
control with a fixed bit flip at the same iteration also still fails.
The other three controls have overlapping wall ranges and median
instruction counts within 0.1%. Some tests ran concurrently with the
first timing pairs on this shared host, so the instruction counts are
a better guide than small differences in elapsed time.

## Reproduction

Build both revisions in RelWithDebInfo with Clang and LLVM 23.1.6,
camada 0.27, Bitwuzla 0.11.1 and mimalloc 3.7.0. Set SV to the c directory
of sv-benchmarks at eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26, CLANG to
the path to clang, and BINARY to either absolute executable path. Run
from the patched build directory. Read INPUT and K from the CSV, using
the patched source root instead of SV for the two tests/vereda inputs.

```sh
taskset -c 35 perf stat -e instructions:u -x, -- timeout -k 1 24 \
  ../vereda.py --bin "$BINARY" --clang "$CLANG" \
  --property-file "$SV/properties/unreach-call.prp" -m32 \
  --incremental-bmc --max-k-step "$K" --k-step 2 "$SV/$INPUT"
```

Run one verifier at a time in CSV order. The CSV labels the patched
binary `vereda` and the original binary `base`. Wall time surrounds
the entire command including the front end and perf. Walk and solve
sum the rounded per-bound timings. Peak memory is in MB.
