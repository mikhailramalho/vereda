# Same-object pointer differences (#1412, PR #1459)

The PR treated any subtraction of two ptrtoint instructions as non-exposing
when the result only reached integer SSA uses, checked callees and returns,
branches, or verifier assumptions and assertions. That consumer restriction is
insufficient across objects: `d = address(s) - address(t)` reveals the address
of s relative to t. An assumption `k == d`, or the corresponding branch, lets
an independently chosen integer rebuild `address(t) + k`. The difference need
never flow directly into inttoptr. Keeping s unexposed then makes fromAddress
miss the write to s, producing a wrong SUCCESSFUL even in ordinary BMC.

The shared integerDifference predicate now also requires both operands to
resolve to the same underlying object. This fixes both its exposure-tracker
use and its holdsNoPointers write-walk use; inspection of the PR found no
separate spelling of the exception. A rejected difference exposes either
operand when that operand's uses are checked.

Object resolution follows LLVM's GEP, cast, phi and select roots. Every root
must agree. For a defined pointer-returning call, every return must identify
one formal argument or global object; a returned formal is mapped to the
actual argument at that call site. Different formals are never assumed equal.
Unresolved, recursive, byval/inalloca and returned-local cases are rejected.
The active-function set remains live while resolving actual arguments, so
cycles through call results and pointer joins also fail closed. This preserves
the PR regression that subtracts `touch(s, 1)` from s, without equating the
separate parameters in the review's dist(a, b) reproducer.

The two review reproducers are now pointer_difference_roundtrip_false and
pointer_difference_callee_false. Both use unreach-call and expect FAILED in
BMC and k-induction. The first also checks the branch spelling. Each native
variant selects the exact difference as its nondeterministic witness and
reaches reach_error with ASan and UBSan enabled; the assertion aborts with no
preceding sanitizer diagnostic. Leak detection is disabled for native runs.
The original PR reports SUCCESSFUL in all six assumption-based invocations
(property, no property, and induction for each program), and in both branch
invocations. Main reports FAILED for all six assumption-based invocations.

The requested CMake/Ninja build succeeds. All ten original PR invocations
retain their verdicts and additional expectations, including both safe tests'
induction proofs. All six new invocations pass, for a focused total of 16.
Both review programs also report FAILED without a property after the fix.
Native variants all reach the expected assertion (SIGABRT), without a preceding
ASan/UBSan diagnostic.

Four targeted array-memsafety cases retain SUCCESSFUL with no-overflow,
incremental BMC and k-induction: openbsd_cstrlen-alloca-1,
openbsd_cstrcmp-alloca-1, openbsd_cstrncat-alloca-2 and cstrspn-alloca-1.
These verdict checks do not establish that induction was needed; the reduced
safe regressions explicitly require induction proofs. No checked case loses
a proof. No benchmark task sweep was run, so the other benchmark cases were
not remeasured.

Both halves of the vereda suite pass:

```
ctest -L vereda -j10 -I 1,,2
100% tests passed, 0 tests failed out of 2089
Total Test time (real) = 116.53 sec

ctest -L vereda -j10 -I 2,,2
100% tests passed, 0 tests failed out of 2088
Total Test time (real) = 145.84 sec
```

Five existing KNOWNBUG invocations skip: interval_calls_contexts_safe in both
modes, termination_pointer_phi_list_safe in both modes, and
path_facts_late_branch. All new invocations run. The review directory is
removed, and git diff --check passes.

The 32_floppy regression comes from the first PR commit's callee exposure
walk, rather than the same-object difference restriction: only the model's
`__vereda_errno` changes from exposed to private when its accessor has no
escaping caller. Its known-byte map is flushed five times instead of once;
other objects' exposure decisions and flush counts are unchanged. The library
can obtain errno independently of the program's call graph, so the shared
exposure predicate now explicitly keeps that model object exposed. This keeps
the callee proof and cross-object fixes. There is no serialized formula growth:
the original PR's bound-1/2 dumps have 1,831,772/1,870,393 bytes and
5,126/5,222 unique term nodes (resolving let aliases); main has
1,857,814/1,896,504 bytes and 5,150/5,246 nodes. Fixed dumps are byte-for-byte
identical to main at both bounds. Both give FAILED on 32_floppy, and with the formulas identical, main's time.
The errno alias test fails natively and under Vereda, with or without this
change; it guards the exposure, not the cost.

Follow-up issues: none.
