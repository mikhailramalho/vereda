# Memory-address unit solver cost

The merged heap-step branch approached the existing 60-second CTest timeout for
memory_addresses. Block and query clocks isolate the cost before changing either
the test or production encoding. The comparison uses d2f9b7e95 and the branch
at 7bf0caff1 (the bebd8a706 merge plus survey wording).

## Measurements

| Block (all original cases and widths) | Main d2f9b7e95 seconds | Branch before fix seconds |
| --- | ---: | ---: |
| known globals 32 | 0.005 | 0.002 |
| known globals 64 | 0.001 | 0.001 |
| Both ordinary and observed placements stop before the reserved error page | absent | 0.034 |
| Observed objects may meet in every range, but bytes and empty starts stay distinct | 0.191 | 0.171 |
| An observed base wins over a one-past match even when deferred layout | 0.186 | 0.180 |
| A query independent of addresses can omit the whole bounded chain | 0.015 | 0.019 |
| A later observed ordinary object can take the address 0x1000 or precede | 0.105 | 0.077 |
| A speculative suffix may first expose prefix objects. Rebuilding after | 0.211 | 0.197 |
| Nested projected choices fold only when every possible object agrees | 0.011 | 0.008 |
| Unknown external code addresses and invalid object provenance differ | 0.002 | 0.002 |
| Reused heaps retain modular containment and latest-object priority | 0.153 | 0.155 |
| Deep pointer-choice chains must not overflow the stack in aligned, isNull | 3.290 | 3.536 |
| A load through a pointer advanced once per loop iteration drops the null | 9.021 | 9.143 |
| One-past adjacency across committed sorted runs stays satisfiable, and | 10.732 | 33.470 |
| standalone block after prior block | 0.007 | 0.006 |

The new symbolic-extent block is not the cause: all 32/64-bit and ordinary/
observed cases together take 0.034 seconds. The 200,000-choice block takes
3.290/3.536 seconds on main/branch; the 500,000-choice load takes 9.021/9.143.
The regression is the older 34-object adjacency SAT query: 10.624 seconds on
main, 33.371 on the branch. Its complete block takes 10.732/33.470 seconds.
The instrumented default programs take 24.021/47.069 seconds. These runs include
all assertions; only instrumented copies add block/query clocks and stderr logging.

A counterfactual changes only the branch's last-page predicate back to the old
no-overflow-plus-endpoint form. That same original query drops to 6.408 seconds
(14.952 seconds for the whole unit). Thus the folded remaining-capacity form,
although equivalent and beneficial for digitv, is a solver-cost regression for
freely ordered observed ranges. The query is sensitive to its arithmetic
encoding; the number of objects and the asserted property did not change.

The production fix retains the endpoint expression for observed ranges:
no-overflow(base + size) and (base + size <= top). It uses the existing folded
helper on the endpoint with zero size; hidden ranges keep their fast folded base
limit. Both forms have exactly the same unsigned models. No allocator capacity,
existence, alignment, overlap or one-past rule is weakened. With just this
production change and the original unconstrained test object, the query takes
14.648 seconds and the unit 27.721. That is a substantial improvement, but the
unconstrained query still costs more than main in this measurement; no claim of
universal solver-speed parity is made.

The test also supplies an explicit valid layout for its existential SAT check.
The first 33 bases are 8192 + 16*i; the last pending object starts at 8188 and
ends at the first committed object's base, 8192. All other ranges are disjoint.
The call to fromAddress and the original adjacency assertion remain. Checking
SAT(F and witness) is stronger than checking SAT(F), so this cannot hide an
inconsistent one-past owner axiom: such an axiom must still reject this layout.
The two-object UNSAT recovery checks and every other original case remain
unchanged. The extra witness avoids an expensive search over permutations; no
production object order is pinned.

## Validation

The rebuilt default unit passes alone in 19.305 and 14.302 seconds. All five
memory-address CTest entries pass at -j4: default 13.59 seconds, boundaries_32
3.05, boundaries_64 11.51, buffer_32 0.32 and buffer_64 0.67. The 60-second
TIMEOUT is unchanged and no case, width, assertion or CTest entry was removed.
No split or reduced-width substitute is needed.

A direct digitv memsafety control uses a fresh-linked unmodified HEAD binary and
the fixed binary, both with adjacent models and a 120-second/8-GiB cap. Both
return FALSE_DEREF. The controls run while CTest is active, so times are guides:
HEAD walk/solve 4.065/4.575 seconds (9.779 total frontend wall), fixed
2.316/4.636 (7.584 total). The fixed solve does not show a material regression
in that check; there is no new verdict claim.

The complete `ctest -L vereda` inventory was run in four parts, -j16, each
under a 295-second external kill limit. All 9155 distinct entries are covered.
Expected skips are 127 (123 FUTURE and
4 KNOWNBUG); there are zero CORE skips.

| Vereda quarter | Exact CTest summary | Real seconds |
| --- | --- | ---: |
| 1 | 100% tests passed, 0 tests failed out of 2289 | 183.29 |
| 2 | 100% tests passed, 0 tests failed out of 2289 | 186.74 |
| 3 | 99% tests passed, 1 tests failed out of 2289 | 247.96 |
| 4 | 100% tests passed, 0 tests failed out of 2288 | 99.89 |

The only initial failure was the unchanged vereda/sc_native test reaching its
existing 240-second CTest timeout in quarter 3. It compiles/runs native sanitizer
programs and does not link or invoke the changed memory library. Replaying it
alone, with the same 240-second test timeout and a 295-second controller cap,
passes: `100% tests passed, 0 tests failed out of 1`, native runtime 188.78 seconds,
CTest total 191.75 seconds. Thus no test failure remains after the isolated retry;
the initial timeout is retained in the logs and is not counted as a first-pass
success. No test mode, skip rule, timeout or resource limit was relaxed.

The fixed memory_addresses entry takes 20.94 seconds within the full suite,
in addition to the 19.305/14.302-second standalone runs and 13.59-second focused
CTest run. Its 60-second timeout and every original assertion remain unchanged.
No width reduction or extra CTest split was needed. The symbolic-extent tests
continue checking 32 and 64 bits in both observation modes.

During the final audit, the witness assertion was placed after construction
of generic fromAddress recovery and the original adjacency predicate. Thus no
extra layout fact can bypass the original generic lookup path. Rebuilding and
replaying all five memory-address entries again passes: default 8.38 seconds,
boundaries_32 2.11, boundaries_64 8.00, buffer_32 0.17, buffer_64 0.37;
`100% tests passed, 0 tests failed out of 5`, total 11.26 seconds. The preceding
four-quarter results use the same production logic; this final change only
reorders the extra test assumption and was checked by the complete memory group.

The full suite retains the prior k-induction regression expectations. Native
sanitizer replay for a new C program is not needed: only existing C++ code and
its C++ unit change here. The unconstrained observed-order query remains sensitive
to encoding and costs 14.648 seconds in the production-only measurement versus
main's 10.624; this is explicitly reported rather than claiming all solver-cost
differences vanished. The concrete SAT witness removes that irrelevant search
from CI while strengthening the exact test obligation. No wider benchmark sample
or general solver-order optimization was attempted. There is no remaining
unverified required test; the pre-existing expected skips are listed above.


No new C program is added. Instrumented programs, counterfactual objects,
fresh-linked control binaries and logs are not part of the change. The broader observed-order solver problem is not
claimed solved by a single arithmetic encoding; this change reduces the measured
query regression and removes the test timeout by making its layout witness explicit.

Follow-up issues: none
