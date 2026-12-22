# Replay candidate inputs from finite loop state closure

## Where the time went

In the gap profile's ten eca-rers2012 and ten combinations falsification
tasks, all twenty runs timed out on 974183b88. Sixteen never got past the
first induction bound. The remaining four last checked a base bound of
3, 5, 5 or 7. Problem11_label00 spent 0.37 s walking. One completed
induction query alone took 29.48 s.

The cost is in several different formulas. The bound-one SMT dump for
Problem11_label00 had 115 signed divisions and 101 signed remainders.
Problem15_label51 had 373 and 206. Problem05_label42+token_ring.01.cil-2
had neither, but contained 17,114 ITEs, 10,308 selects and 7,838 stores.
At 99 Hz, user-space perf samples attributed 30.83% on Problem11_label00
and 4.85% on that token ring task to CaDiCaL propagation alone. Experiments
with scalar abstract steps, dropping residual division constraints in
abstract queries, and disabling division abstraction gave no verdict on
a five-task subset within the same budget.

## Reuse the path that the analysis already walked

Finite state closure sometimes visits the error before any solver query.
It used to discard the route when returning control to induction. Keep
a persistent log of integer input calls and their restrictions, sharing
the prefix at forks. Recover a candidate sequence backwards, using the
last narrowed lower endpoint minus the affine offset at each call, or
zero for a free input. A fresh call ends the previous invocation even at
the same site. This history stays outside the coverage key. It uses the
same storage limit in entries as the closure fact budget, independently
of that budget. Exhaustion disables replay and leaves the proof alone.

Replay from entry with summarisation off, allowing the number of header
visits on the path within the existing induction limit. Match every input
to its call site. Only a real violated property in the ordinary BMC
solver and witness path can yield a verdict. A path through an abstract
state may diverge, fail an assumption or run out of inputs. Discard the
private walk and continue with the original symbolic search in those
cases. Neither a safety result nor a change in the induction schedule
can follow from the proposed values.

## Paired measurements

Both builds used LLVM 23.1.6 and camada 0.27. Each task ran through
vereda-wrapper.py for ILP32 unreach-call with incremental BMC and
k-induction, query tracing, two CPUs, 6 GiB address space and 60 s wall
time including compilation. Five tasks ran at once. Times below include
the wrapper and witness output.

| Sample | Correct before → after | Wrong before → after | Timeout before → after | Sum of wall seconds before → after |
| --- | ---: | ---: | ---: | ---: |
| eca-rers2012 | 0 → 6 | 0 → 0 | 10 → 4 | 601.73 → 286.68 |
| combinations | 0 → 6 | 0 → 0 | 10 → 4 | 601.76 → 317.50 |

Eighteen runs tried replay. Twelve produced FALSE_REACH in 2.10 to
18.23 s and six resumed induction. Two yielded no candidate inputs.
For each success I extracted the function return values from witness.yml,
linked the original C program with a harness returning those values in
order using GCC -m32 -O0 -fwrapv, and ran it under qemu-i386. All twelve
reached the assertion in reach_error after consuming exactly the proposed
inputs, between 8 and 136 calls. This checks the concrete sequences
independently of the verifier. It does not check every witness location.

The tests exercise repeated inputs from the same site and a divergent
replay at both widths. The counter example now compares two independent
fresh inputs to keep the original invariant proposal check on the fallback
path.

Before rebasing, the CTest selection matching kinduction, k-induction,
cycle_inputs, floating or probe took 310.71 s with 2,034 passes, 115 skips
(including is_pointer_invariant_list at 300 s) and zero failures. After
rebasing onto 34e6b7644, all 48 focused induction tests passed in 8.78 s
and the twelve successful samples still returned FALSE_REACH.

Follow-up issues: none.
