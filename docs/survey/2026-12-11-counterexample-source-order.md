# Source assignment order during global promotion (#1456)

The counterexample for cex_heap_pointer_resume_main.c printed copy = holder
before hits = 1. I isolated the change with temporary module dumps immediately
before and after promoteEntryGlobals in src/ir/load.cpp, and compared the final
--dump-ir-only output. Before promotion, the store to hits precedes the copy
record attached to the assertion. Immediately after promotion, the store still
precedes copy, but the newly inserted hits debug value follows copy. The final
mem2reg, loop-simplify, lcssa pipeline removes the store and preserves that
already incorrect record sequence. The ordering error is in our promotion
helper, rather than LLVM's mem2reg pass. Temporary instrumentation was removed.

LLVM instruction iterators carry a head bit specifying whether insertion is
before the records attached to an instruction. std::next(s->getIterator())
selects the following instruction after its attached records. Set its head bit
before inserting the promoted store's debug value: the store assignment occurs
before all existing records at that position. The prepared IR now contains
hits followed by copy. No trace or witness sorting is necessary; execution
order across blocks, calls and loop iterations remains the walker's order.
This changes debug information only, not program instructions or verdicts.

The existing heap-pointer resume test now explicitly requires hits = 1 before
copy = holder, in both pointer widths. A new scalar loop test requires the
sequence hits = 1, copy = 1, hits = 2, copy = 2, hits = 3, copy = 3, also in
both widths. The original binary produces copy before hits on every iteration;
the fixed binary produces the required sequence. Both report VERIFICATION
FAILED. This also checks that records from different iterations are not grouped
by source location. The test uses a defined reach_error under unreach-call.

Native clang ASan/UBSan runs of both C tests exit 1, with no sanitizer
diagnostics, matching their failing reachability/assertion expectations.
Temporary native implementations of the verifier builtins choose n = 3 and
implement assumptions and assertions; the loop has no nondeterministic input.
Leak detection was disabled: LeakSanitizer fails under the sandbox's ptrace
setup even for the allocation-free loop test. The heap test also leaves its
allocation live on exit.
All 32 cex_* test invocations pass, including both new loop invocations.
Both requested full-suite shards pass: 100% tests passed, 0 tests failed out
of 2082 (66.46 seconds) for -I 1,,2, and out of 2081 (85.20 seconds) for
-I 2,,2. Five invocations are skipped: both interval_calls_contexts_safe
runs, path_facts_late_branch, and both termination_pointer_phi_list_safe runs.
The build and all tests ran on CPUs 20-39.

Follow-up issues: none.
