# Recover private objects through projected pointer choices

Issue #613 reports a spurious reach-error violation in
hardware-verification-array/btor2c-lazyMod.safe_linked_list_fifo_n2d4.
Current main a3f60054 reproduces FALSE_REACH with -m64, the unreach-call
property, --unwind 5 and --no-unwinding-assertions. Disabling array-loop
summaries does not remove it.

The failure is in candidate discovery, not the stored byte values. Advancing
a nested choice of pointers constructs a pointer whose object ID is an extract
of that choice. Terms::extract deliberately avoids distributing through nested
choices to keep construction cost bounded. Memory::candidates recognizes plain
choices but previously treated that extract as a pointer loaded from memory.
Its fallback enumerates address-exposed objects, omitting private objects the
nested choice actually selects. Consequently prepare may fail to flush their
known bytes, and reads or writes may consult shared memory instead of the
private arrays. An unconstrained initial byte can then become the spurious
0xFE value reported in the issue.

Add Terms::projectedChoice: recognize a choice either directly or immediately
beneath an extract, returning its guard and projected arms. Candidate discovery
and Memory::into use the same traversal; into retains its existing memoization. The existing worklist and visited set walk each projected
choice once; hash-consing shares repeated projections. No global distribution
of extracts or broad enumeration of private objects is required. Memory never
inspects encoder nodes or LLVM internals.

The fully initialized C regression has three two-byte arrays whose values are
masked to two bits, selects one through two symbolic guards, and reads it at a
symbolic index. Main b10cbdbe gives a false assertion failure, while the fix
passes. Extend it to write through the choice and verify the selected value and
the bounds on all three arrays. A failing variant checks the opposite of the
stored value to guard against vacuous success. All fixtures run at -m32 and -m64. Additional regressions cover a pointer
reassigned through nested choices on successive loop iterations, and a pointer
field extracted from a choice of structs containing a pointer and a long.
Each has an inverted-assertion variant, and all arrays are initialized.

## Validation

Build RelWithDebInfo with LLVM 23.1.6, camada 0.26 and mimalloc 3.7.0, pinned
to cores 40-79. After merging main 0e1b20c1, the full Vereda CTest run has zero
failures among 1,073 entries, with the existing lib_sprintf_overflow skip, and
completes in 29.47 seconds.
The imported sample uses -LE vereda -I 1,8000,7 -j36 and has zero failures.

The original benchmark returns TRUE for all eight combinations of -m32/-m64,
--unwind 3/5, and array-loop summaries enabled/disabled. Wall times range from
0.184 to 0.250 seconds. At the reported -m64 bound 5, the default-summary run
completes in 0.250 seconds and the no-summary run in 0.247 seconds.

Diagnostic experiments independently disabled complete-object flush compression,
uniform known-byte load folding, select folding without lambdas, and encoder
path-fact learning; each still reproduced the failure. Disabling private object
storage or conservatively including every object in the unresolved fallback
removed it. Those broad changes were discarded in favor of precise traversal
of projected pointer choices.

The [ReachSafety BenchExec run](https://github.com/mikhailramalho/vereda/actions/runs/46444027201)
covers 14 categories at 60 seconds per task on sv-benchmarks f3feef51. Its
results and verdict changes remain pending review before merging.
