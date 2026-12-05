# Resolve the LOCK marker once per walk

Follow-up to #942 and #945. The first measured implementation is preserved at
`a889a470d409171d70860bf1ec4581b239dd661e`, with its original binaries, source
snapshots and measurements. Its uthash control showed roughly ten percent more
CPU time, mostly in solving, as the original survey records. That observation
does not establish metadata lookup as the solver cost's cause.

The module is immutable during walking. Resolve its loader-owned marker once
when constructing a Walk, then compare the called function's pointer with the
cached identity. There is no global cache. A missing registry or a pruned
helper yields null; input metadata and same-name user functions still cannot
supply marker identity. This removes a StringMap lookup from every ordinary
call without changing marker semantics.

The cache-only candidate's all-target build and correctness checks used CPUs
30-39 and at most eight workers. All 32 focused configurations passed in 1.92
seconds. The full Vereda selection contained 1993 tests: 1992 passed and one
existing test was skipped, in 122.78 seconds. The imported asm/atomic
selection contained 43 tests: 12 passed and 31 were skipped, in 2.34 seconds.
The pruned-null, pure-name collision, forged registry, reached and dead
assembly controls remain covered. All 18 prepared IR modules match the exact
main baseline after removing the driver prelude and temporary ModuleID; that
does not prove final solver-query identity.

The future measurement harness records each execution's actual inherited CPU
affinity before exec and its selected core in the CSV. Historical logs remain
intact, including their originally missing per-pair affinity. An early paired
screen checked the two originally flagged tasks. On CPU 30, gcd_1+newton_2_5
used CPU 104.11/103.36 seconds and RSS 278572/297088 KiB (base/head), giving
ratios 0.9928 and 1.0665. On CPU 31, uthash used CPU 82.93/83.51 seconds and
RSS 528364/529692 KiB, giving ratios 1.0070 and 1.0025. Both pairs completed
SUCCESSFUL. The observed affinities matched the recorded CPU for both
binaries. These controls do not establish why the prior solver-time difference
changed.

The cached candidate before the pointer-guard correction completed all 18
historical pairs: ten FAILED and eight SUCCESSFUL per binary, with all
verdicts matching and no censored runs. CPU totals were 1261.79/1260.80
seconds (base/head). The maximum CPU ratio was 1.0670 and the maximum RSS
ratio was 1.0575. Frozen hashes and actual recorded affinities were checked.
The screen used at most three workers on CPUs 30-32, a 200-second wall cap and
a 6 GB address-space cap. Other agents occupied disjoint cores on the shared
host; no own build, suite or other measurement overlapped it. These are
shared-host diagnostics, not a stable speedup claim.

A later read-only review found that the new legality gate rejected the
existing pointer-typed XCHG lowering. The final guard admits integral
pointer-valued memory for XCHG/CMPXCHG only, using the pointer type's actual
DataLayout width of 32 or 64 bits and matching an explicit instruction width.
The existing lowerer still decides supported types and address spaces. This
does not implement pointer CMPXCHG support from #934.

Native LP64 and ILP32 data, null and function-pointer XCHG controls exit
successfully. The base and final verifier report SUCCESSFUL; the measured
pre-guard candidate incorrectly reports UNKNOWN. False assertions abort
natively and report FAILED in base and final, versus UNKNOWN before the guard
correction. A partial-width XCHGL on a 64-bit pointer slot executes natively
but remains conservatively UNKNOWN in all verifier versions. All 37 final
focused configurations pass in 2.14 seconds. The final full selection contains
1998 tests: 1997 passed and one existing test was skipped, in 122.84 seconds.
The final imported selection contains 43 tests: 12 passed and 31 were skipped,
in 2.36 seconds. All eighteen final prepared IR modules are byte-identical to
the preserved measured pre-guard candidate after removing the driver prelude
and temporary ModuleID. No affected IR required timing again; there is no
fresh timing claim for the final pointer guard. The timing numbers above
belong explicitly to the pre-guard candidate. An unpublished isolated
combination with the #943 optional printing-pointer follow-up also builds and
passes all 55 selected configurations in 2.65 seconds. The standalone branch
remains based on main.

Follow-up issues: #945 tracks the observed cost and unresolved cause.
