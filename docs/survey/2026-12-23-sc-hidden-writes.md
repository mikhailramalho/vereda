# Which writes can another thread observe?

The [Deagle paper](https://doi.org/10.1007/978-3-030-99527-0_25)
uses from-read order. If a read takes its value from W, it precedes
every enabled later write to the same location. The
[stability study](https://doi.org/10.1007/978-3-031-90643-5_1)
shows how deriving edges only when one particular premise arrives can
miss consequences. Here SC still checks the complete order with clocks.
We use a static contradiction to eliminate individual sources before
building read choices, without an incremental closure or solver callbacks.

For a foreign read R to take W rather than a replacement V in the
same thread, W must precede R. If V runs, R must precede V. We check
equal addresses and widths, distinct clocks and two ways to rule that out.

* A certified mutex section has a single rank with contiguous slots for
  its thread. W's guard must imply V's. No foreign clock fits in between.
* W's guard entails that a balanced atomic region is open. There is no
  end marker before V. If R follows W then some later end must run before
  R. Either W itself implies V or the disjunction of all possible later
  end guards implies V. This second case matters for continuation guards.
  A cut before V can disable it but leaves no way for R to follow W.

This also eliminates the lower bound W would impose on R's source
clock. Whenever that bound applies, V supplies a stronger one. Repeated
replacements compose in program order. A reverse scan considers the
next store per thread and cell, independently of other threads' event
order. A different symbolic address blocks that proof. Local reads,
including the read half of an RMW, still observe intermediate stores.
Initialization, snapshot encoding and synchronization cells are unchanged.

An experiment also removed initialization alternatives after a known
predecessor. The formula became slightly smaller on airline-10, but
circular_buffer_bad median solving rose from 1.92 to 2.29 seconds.
The submitted change leaves those alternatives alone.

## Measurement

Compared Release builds against d7eaa8201 with LLVM 23 and Bitwuzla.
Use --unwind 12 with default checks for the stress case. Add
--property unreach-call only for SV-Benchmarks. Run in
base, patch, patch, base, base, patch order and take median solver
seconds. For formula size add --dump-smt-too separately.

The stress case uses one initially zero global _Atomic int x. A worker
writes constants 1 through N to x in one __VERIFIER_atomic_begin/end
pair. Main creates the worker, reads x ten times and joins. Each read
uses its own local r and immediately checks __VERIFIER_assert(r == 0 ||
r == N). Spell out all stores and reads. All 13 checks pass in each case, including the ten explicit assertions.
A previous measurement used unreach-call on this input and measured
only the three implicit thread obligations. These numbers replace it.
All ten sc_source clocks disappear. This tests the targeted mechanism,
not its prevalence.

| Stores | Base bytes | Patch bytes | Base seconds | Patch seconds |
|---|---:|---:|---:|---:|
| 4 | 39532 | 29156 | 0.687 | 0.109 |
| 12 | 64224 | 33225 | 1.637 | 0.097 |
| 32 | 125509 | 42871 | 3.888 | 0.132 |

On SV-Benchmarks c/pthread-deagle/*.i and c/pthread-wmm/mix000.opt.c
the following controls had byte-identical SMT dumps and unchanged
verdicts. Runs shared the machine with regression tests. The small
timing differences do not demonstrate a suite-wide improvement.

| Task | Base seconds | Patch seconds |
|---|---:|---:|
| airline-5 | 0.809 | 0.841 |
| airline-10 | 3.704 | 3.790 |
| arithmetic_prog_bad | 2.640 | 2.803 |
| arithmetic_prog_ok | 0.797 | 0.746 |
| circular_buffer_bad | 1.929 | 1.674 |
| floating_read-5 | 0.220 | 0.280 |
| floating_read-10 | 0.750 | 0.818 |
| mix000.opt | 8.995 | 8.832 |

All 651 CTests matching vereda/(sc_|pthread_|deadlock_) excluding
sc_native passed. The expanded schedule oracle checks intermediate
local observations, conditional overwrites, separate regions and
symbolic aliases in both creation orders. Direct ledger tests check
source clock elimination, including an optional RMW with and without
a prefix cut.

Follow-up issues: none
