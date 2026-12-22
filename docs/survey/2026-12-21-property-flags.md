# Property flags and wrapper verdicts

Issue #2321 moves SV-COMP policy out of the executable. The binary and front
end no longer parse `--property`. `checks::Property` remains a failure-kind enum;
`walker::Property` and the witness Specification enum are removed.

## Behavior replacement contract

The source-site inventory below was collected before editing the implementation;
its line numbers refer to the original branch head. The following table records
the implemented replacement for each behavior family.

| Old selector behavior | General flags or replacement |
| --- | --- |
| All's runtime failure selection | `--runtime-checks` selects modeled runtime preconditions, ordinary assertion failures and non-arithmetic traps. Existing individual UB flags still select instrumentation. |
| NoOverflow's arithmetic trap selection | `--sanitizer-checks`, plus existing signed overflow and shift instrumentation flags. Other default UB flags are explicitly disabled by the wrapper. |
| UnreachCall skips a function body and fails at its call | `--error-call NAME`; the wrapper uses reach_error. Loop summaries receive the actual name. |
| Uncounted assertion behavior | Preserve existing path termination and assertion-as-assumption behavior under disabled runtime checks; disabling a failure report must not accidentally admit new continuations. |
| Uncounted writes to constant objects end their paths | `--prune-const-writes`. Pointer checks alone cannot express this: disabling them also used to disable this precondition. The separate narrow flag preserves the old crash semantics without reporting pointer violations. Read-only string folding uses the same guarantee. |
| Error labels | Existing `--error-label`, enabled by the assertion family or a configured error-call target; proof eligibility never suppresses an explicit location. Preserve multi-property continuation. |
| ValidFree | `--invalid-free-check` with dereference checking disabled. |
| ValidMemSafety pointer/free obligations | Existing `--ub-pointer-check`, plus `--memory-event-checks` for the completed concurrent memory ledger. |
| ValidMemSafety unreachable leaks | `--memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak`. Preserve frame/global roots, thread-local roots, ledger admission, deferred checks and exit handling. |
| ValidMemCleanup unfreed objects | `--memory-cleanup-check`; keep main return, exit variants, abort and assertion-failure handling. |
| Termination and recurrent searches | `--termination`, a separate mode with the same unwinding conflict and bodyless reach_error convention. Preserve ranking helpers, checked lassos, mutex-only behavior, summary restrictions, callback refusals and bound checks. |
| NoDataRace obligations | Existing `--ub-data-race-check`; race-only proof shortcuts require all unrelated obligations to be disabled. |
| Selected sink boundary during call expansion | Preserve the actual `--error-call` target when preparing repeated loop-containing callees; do not inline its failure boundary away. |
| Unbounded formatted input | Retain the existing scanf switch; pointer-family selection suppresses irrelevant checks, while memory safety still requires length violations. |
| Normal-exit state merging | Key it on actual unreachable-leak tracking and abnormal-exit policy, independently of the concurrent memory ledger selector. |
| Property-restricted induction and simple paths | Predicates over enabled obligations: runtime checks, sanitizer traps, error calls, pointer/free checks, leaks, memory events, races, deadlocks and termination. Finite-base and affine restrictions remain in place. |
| Thread admission and sequentialization | The same ledger capability restrictions, expressed using enabled obligations. Preserve generic leak-flag versus completed-ledger distinctions when selecting proof copies. |
| IR preparation and overflow absence proofs | Actual UB flags, runtime/termination mode and leak-root requirements; preserve the pre-transformation overflow inventory. |
| INFO check families and validation | Read the enabled obligations. Competition-specific conflicting options are validated in the wrapper; obsolete binary property conflicts disappear. |
| SV-COMP verdict output | Binary prints generic verification status, failed check kind and failed property id. Wrapper maps exact status/check-kind records to competition words. Bound failures stay UNKNOWN. |
| Witness selection | Wrapper requests correctness evidence and the supported violation kind with general witness flags. No violation witness for overflow, memory or termination failures. Preserve invariant-input alias protection and explicit output paths. |
| Witness specification and invariant filtering | `--witness-specification FILE` (the property file) and `--witness-invariants`; the binary no longer selects formulas from an enum. Race format remains determined by the failed check kind. |

`--runtime-checks` groups existing modeled preconditions that lack individual
switches, including library preconditions and assertion assumptions. It is
necessary to preserve existing handling of excluded failures. The wrapper also
passes the existing UB toggles explicitly. `--memory-event-checks` retains the
specialized completed-thread-ledger obligation family rather than silently
substituting the sequential heap leak model. Neither flag introduces a check.

Proof shortcuts that specifically audit reach_error remain restricted to that
configured name. Other error-call names still fail at the call without walking
the body; the CLI regression checks a defined empty function with and without
k-induction. A restricted proof never treats an arbitrary name as a certificate.

## Regression migration

Tests no longer name properties. Each of the 1,702 `--property X` RUN lines
in 809 files was rewritten to the flags X stands for. Only the flags a default
leaves on are named, since the others are off already:

| Property | RUN flags |
| --- | --- |
| unreach-call | `--runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error` |
| no-overflow | `--runtime-checks=false --ub-pointer-check=false` |
| termination | `--termination` |
| no-data-race | `--runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check` |
| valid-free | `--runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --invalid-free-check` |
| valid-memsafety | `--runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak` |
| valid-memcleanup | `--runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check` |

`--prune-const-writes` follows unless the line turned the pointer check off,
as the wrapper does. Leak, uninit, division and VLA flags that a property
used to override were dropped from those lines. A line with `--witness` also
names the property file (`--witness-specification=%S/.../X.prp`) and, as the
wrapper does, `--witness-invariants=false` and `--violation-witness=false`
where that property had them off. `--property all` was dropped.

The binary prints no SV-COMP word, so expectations of one now match its output:
TRUE becomes `VERIFICATION SUCCESSFUL`, UNKNOWN becomes `VERIFICATION UNKNOWN`
or a failed unwinding check, and each FALSE word becomes the `FAILED CHECK:`
kinds the wrapper maps to it (`non-termination`, `assertion` for reach_error,
`data-race`, `memory-leak`, the free kinds, or any other kind for a
dereference). Tests that run through a property file (`-p`, `--property-file`)
still go through vereda-wrapper.py and still expect the SV-COMP words, so the
mapping keeps its own coverage. The Python drivers take the wrapper's own
flags from `vereda_properties.profile_flags`, and the ESBMC importer gives
reach-only tests unreach-call's flags. run.py and bench.py translate nothing.

The guard-mutation tree, installed scripts and BenchExec program bundle
include `vereda_properties.py`. BenchExec still parses the wrapper's verdict
words.

## Source-site inventory

Each row records a property-selector reference and its replacement family.
Line numbers refer to the unchanged source. Multiple references on a line share
one row. This inventory deliberately excludes `checks::Property` failure tags.
The replacement contract above supplies the semantic details for these families.

| Source site | Existing reference | Replacement family |
| --- | --- | --- |
| `src/driver/main.cpp:225` | All | individual enabled checks |
| `src/driver/main.cpp:226` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:228` | NoDataRace | data-race check |
| `src/driver/main.cpp:229` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:230` | ValidFree | invalid-free check |
| `src/driver/main.cpp:232` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:235` | ValidMemCleanup | memory-cleanup check |
| `src/driver/main.cpp:238` | Termination | termination mode |
| `src/driver/main.cpp:241` | All | individual enabled checks |
| `src/driver/main.cpp:281` | All | individual enabled checks |
| `src/driver/main.cpp:324` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:325` | NoDataRace | data-race check |
| `src/driver/main.cpp:326` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:327` | Termination | termination mode |
| `src/driver/main.cpp:328` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:329` | ValidMemCleanup | memory-cleanup check |
| `src/driver/main.cpp:336` | All, UnreachCall | individual enabled checks; error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:337` | NoDataRace | data-race check |
| `src/driver/main.cpp:432` | All | individual enabled checks |
| `src/driver/main.cpp:434` | NoDataRace | data-race check |
| `src/driver/main.cpp:440` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:445` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:453` | ValidFree | invalid-free check |
| `src/driver/main.cpp:455` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:457` | ValidMemCleanup | memory-cleanup check |
| `src/driver/main.cpp:469` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:602` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:645` | Termination | termination mode |
| `src/driver/main.cpp:743` | All, UnreachCall | individual enabled checks; error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:744` | NoOverflow, ValidFree | sanitizer-only obligations; invalid-free check |
| `src/driver/main.cpp:745` | ValidMemSafety, ValidMemCleanup | pointer/free checks, unreachable leaks and abnormal-exit policy; memory-cleanup check |
| `src/driver/main.cpp:942` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:979` | All | individual enabled checks |
| `src/driver/main.cpp:1013` | All | individual enabled checks |
| `src/driver/main.cpp:1576` | All | individual enabled checks |
| `src/driver/main.cpp:1589` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:1644` | Termination | termination mode |
| `src/driver/main.cpp:1658` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:1662` | NoDataRace, All | data-race check; individual enabled checks |
| `src/driver/main.cpp:1684` | Termination | termination mode |
| `src/driver/main.cpp:1781` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:1800` | NoOverflow, UnreachCall | sanitizer-only obligations; error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2144` | Termination | termination mode |
| `src/driver/main.cpp:2145` | NoDataRace | data-race check |
| `src/driver/main.cpp:2146` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2147` | ValidMemCleanup | memory-cleanup check |
| `src/driver/main.cpp:2149` | ValidFree | invalid-free check |
| `src/driver/main.cpp:2150` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:2151` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:2178` | All | individual enabled checks |
| `src/driver/main.cpp:2187` | All | individual enabled checks |
| `src/driver/main.cpp:2195` | Termination | termination mode |
| `src/driver/main.cpp:2199` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2204` | ValidFree, ValidMemSafety | invalid-free check; pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:2206` | ValidFree | invalid-free check |
| `src/driver/main.cpp:2245` | All | individual enabled checks |
| `src/driver/main.cpp:2255` | All | individual enabled checks |
| `src/driver/main.cpp:2256` | All | individual enabled checks |
| `src/driver/main.cpp:2257` | All | individual enabled checks |
| `src/driver/main.cpp:2258` | All | individual enabled checks |
| `src/driver/main.cpp:2259` | All | individual enabled checks |
| `src/driver/main.cpp:2260` | All | individual enabled checks |
| `src/driver/main.cpp:2261` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:2263` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:2265` | All | individual enabled checks |
| `src/driver/main.cpp:2266` | Termination | termination mode |
| `src/driver/main.cpp:2267` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2271` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2274` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:2284` | UnreachCall, All | error-call-only obligations / error-call dispatch; individual enabled checks |
| `src/driver/main.cpp:2296` | NoOverflow, ValidMemSafety | sanitizer-only obligations; pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:2300` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/driver/main.cpp:2339` | All, UnreachCall | individual enabled checks; error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2340` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:2342` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2374` | NoDataRace | data-race check |
| `src/driver/main.cpp:2380` | NoDataRace | data-race check |
| `src/driver/main.cpp:2389` | Termination | termination mode |
| `src/driver/main.cpp:2395` | Termination | termination mode |
| `src/driver/main.cpp:2485` | Termination | termination mode |
| `src/driver/main.cpp:2545` | Termination | termination mode |
| `src/driver/main.cpp:2552` | Termination | termination mode |
| `src/driver/main.cpp:2589` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:2630` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2678` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2794` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:2795` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:2930` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:3022` | NoOverflow | sanitizer-only obligations |
| `src/driver/main.cpp:3246` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:3260` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:3284` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/driver/main.cpp:3419` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:702` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:708` | All, UnreachCall | individual enabled checks; error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:709` | NoOverflow, NoDataRace | sanitizer-only obligations; data-race check |
| `src/walker/walker.cpp:710` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:711` | Termination | termination mode |
| `src/walker/walker.cpp:1499` | Termination | termination mode |
| `src/walker/walker.cpp:1649` | Termination | termination mode |
| `src/walker/walker.cpp:1990` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:2771` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:2974` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:5754` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:6176` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:6694` | Termination | termination mode |
| `src/walker/walker.cpp:6902` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:7730` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:7898` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:8321` | Termination | termination mode |
| `src/walker/walker.cpp:8412` | Termination | termination mode |
| `src/walker/walker.cpp:8423` | Termination | termination mode |
| `src/walker/walker.cpp:8984` | Termination | termination mode |
| `src/walker/walker.cpp:8989` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:8990` | NoOverflow | sanitizer-only obligations |
| `src/walker/walker.cpp:10247` | Termination | termination mode |
| `src/walker/walker.cpp:10557` | Termination | termination mode |
| `src/walker/walker.cpp:10565` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:10947` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:10991` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:11017` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:11046` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:11835` | Termination | termination mode |
| `src/walker/walker.cpp:11870` | UnreachCall, NoOverflow | error-call-only obligations / error-call dispatch; sanitizer-only obligations |
| `src/walker/walker.cpp:11990` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:12025` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:12030` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:12201` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:12206` | UnreachCall | error-call-only obligations / error-call dispatch |
| `src/walker/walker.cpp:12608` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:12621` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:12664` | Termination | termination mode |
| `src/walker/walker.cpp:12844` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:14602` | All, NoOverflow | individual enabled checks; sanitizer-only obligations |
| `src/walker/walker.cpp:14629` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:14639` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:14737` | ValidMemCleanup | memory-cleanup check |
| `src/walker/walker.cpp:14738` | All | individual enabled checks |
| `src/walker/walker.cpp:14743` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:14744` | All | individual enabled checks |
| `src/walker/walker.cpp:14760` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:15306` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:15715` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.cpp:16195` | All, ValidFree | individual enabled checks; invalid-free check |
| `src/walker/walker.cpp:16196` | ValidMemSafety | pointer/free checks, unreachable leaks and abnormal-exit policy |
| `src/walker/walker.h:128` | All | individual enabled checks |
| `src/walker/walker.h:163` | All | individual enabled checks |
| `src/walker/ranking.cpp:1250` | Termination | termination mode |

## Indirect selection gates

The following original walker sites use the shared failure-family gate or the
pointer option whose default value used to interact with property selection.
They are included in the audit even when they do not directly name the enum.
Runtime failures use `--runtime-checks`; arithmetic traps use
`--sanitizer-checks`; pointer/free families use their explicit switches. Constant
writes and read-only string folding use `--prune-const-writes` when pointer
failure reports are disabled.

| Original walker line | Gate |
| --- | --- |
| 681 | `prunedRelations = opts.pointerCheck && counts(false) && !opts.multiProperty;` |
| 702 | `mem.trackGarbage = counts(false) &#124;&#124; opts.property == Property::ValidMemSafety;` |
| 5753 | `analysis::Counted{opts.assertions && counts(false), counts(true),` |
| 5754 | `opts.property == Property::UnreachCall, counts(false)},` |
| 11307 | `if ((!prev &#124;&#124; !prev->doesNotReturn()) && opts.assertions && counts(false))` |
| 12184 | `if (counts(!zero)) {` |
| 12201 | `if (opts.property != Property::UnreachCall && !(opts.assertions && counts(false)))` |
| 12218 | `if (counts(false) && !t.isFalse(zero))` |
| 12221 | `if (counts(true) && !t.isTrue(zero))` |
| 12243 | `if (counts(overflow) && (overflow &#124;&#124; bounds &#124;&#124; opts.assertions))` |
| 12315 | `if (counts(false))` |
| 12322 | `if (!counts(false))` |
| 12360 | `storeChecks(at, touched, p, 1, st, counts(false));` |
| 12436 | `if (kind->getZExtValue() < 2 && counts(false))` |
| 12442 | `if (counts(false))` |
| 12480 | `if (align <= 1 &#124;&#124; !counts(false))` |
| 12514 | `if (!counts(false))` |
| 12539 | `if (!counts(false))` |
| 12621 | `if (!counts(false) && opts.property != Property::ValidMemSafety)` |
| 12667 | `if (opts.assertions && counts(false))` |
| 12682 | `if (!counts(false)) {` |
| 12843 | `(scanf &#124;&#124; print) && opts.pointerCheck &&` |
| 12844 | `(counts(false) &#124;&#124; opts.property == Property::ValidMemSafety))` |
| 14592 | `return counts(true);` |
| 14593 | `return ir::isSanitizerTrap(f->getName()) && counts(false);` |
| 14601 | `bool counts(bool sanitizer) const {` |
| 14629 | `return opts.pointerCheck && (counts(false) &#124;&#124; opts.property == Property::ValidMemSafety);` |
| 14672 | `if (!opts.pointerCheck)` |
| 14678 | `if (!counts(false)) {` |
| 15209 | `bool sizeChecked = opts.vlaSizeCheck && counts(false);` |
| 15232 | `if (!opts.uninitCheck &#124;&#124; !counts(false))` |
| 15715 | `if (!opts.pointerCheck &#124;&#124; (!counts(false) && opts.property != Property::ValidMemSafety))` |
| 15888 | `if (!opts.uninitCheck &#124;&#124; !counts(false))` |
| 15948 | `if (opts.pointerCheck) {` |
| 16195 | `if (opts.pointerCheck && (opts.property == Property::All &#124;&#124; opts.property == Property::ValidFree &#124;&#124;` |

Ranking transition walks explicitly keep pointer checks and constant-write
pruning disabled. They must not discard arbitrary states using a failed memory
precondition. Concrete lasso replays and declaration-evidence walks preserve the
old constant-write pruning. The readonly-store refusal regression checks this
distinction in both architectures.

## Witness and output interfaces

The binary does not emit TRUE, FALSE_REACH, FALSE_OVERFLOW, FALSE_DATARACE,
FALSE_FREE, FALSE_DEREF, FALSE_MEMTRACK, FALSE_MEMCLEANUP or FALSE_TERMINATION.
The wrapper emits those exact final words so the BenchExec parser remains
compatible. It forwards streamed diagnostic output and preserves execution errors.

The ESBMC competition wrapper was inspected locally: it separates property flag
construction from result classification, and uses an abnormal-exit leak switch
for memory safety. This refactor follows that separation.

The witness module still consumes failure kinds for race sequences and clock
rendering. `--witness-specification` names the property file whose CHECK
lines the witness carries (a file, so that RUN lines can name it); with it, a
proof writes a correctness witness, so the binary needs no separate switch for
that. Without it a violation witness names unreach-call, or no-data-race for a
race, as before. Source invariant inclusion is an explicit option.

## Validation

The whole `vereda` label ran in two halves: 4,668 tests with one failure and
4,667 with one failure, every other one passing or a FUTURE or KNOWNBUG skip
(no CORE test skipped). The first failure, sc_native, compiles the SC tests
natively and does not run Vereda; it ran out of its 240 s under the full load
and passed alone (230 s). The second was a test expecting the old wording of
the wrapper's pointer-check conflict message, now updated. The libm_fold
compile error seen once while this work was first written did not recur.

The ESBMC importer test, the CLI tests and every Python driver changed here
pass. Through vereda-wrapper.py, 30 sv-benchmarks tasks, five or six per property,
give the same answer, exit code and witness on main and with this change
(witnesses compared without their uuid, creation time, producer and version lines):

| Property | Task | Bits | Main | This change | Witness |
| --- | --- | --- | --- | --- | --- |
| unreach-call | `recursive-simple/afterrec-1.c` | 32 | FALSE_REACH (1) | FALSE_REACH (1) | equal |
| unreach-call | `recursive-simple/afterrec-2.c` | 64 | TRUE (0) | TRUE (0) | equal |
| unreach-call | `floats-cbmc-regression/float-no-simp1.c` | 32 | TRUE (0) | TRUE (0) | equal |
| unreach-call | `floats-cbmc-regression/float-no-simp3.c` | 64 | TRUE (0) | TRUE (0) | equal |
| unreach-call | `bitvector-regression/implicitfloatconversion.c` | 32 | FALSE_REACH (1) | FALSE_REACH (1) | equal |
| unreach-call | `loop-acceleration/diamond_1-1.c` | 32 | TRUE (0) | TRUE (0) | equal |
| no-overflow | `termination-restricted-15/NO_00.c` | 32 | TRUE (0) | TRUE (0) | equal |
| no-overflow | `termination-restricted-15/Ex05.c` | 64 | TRUE (0) | TRUE (0) | equal |
| no-overflow | `termination-restricted-15/NO_21.c` | 32 | TRUE (0) | TRUE (0) | equal |
| no-overflow | `termination-restricted-15/WhileDecr.c` | 64 | TRUE (0) | TRUE (0) | equal |
| no-overflow | `termination-restricted-15/Loop-2.c` | 32 | TRUE (0) | TRUE (0) | equal |
| termination | `termination-restricted-15/NO_00.c` | 32 | FALSE_TERMINATION (1) | FALSE_TERMINATION (1) | none |
| termination | `termination-restricted-15/Ex05.c` | 64 | FALSE_TERMINATION (1) | FALSE_TERMINATION (1) | none |
| termination | `termination-restricted-15/NO_21.c` | 32 | FALSE_TERMINATION (1) | FALSE_TERMINATION (1) | none |
| termination | `termination-restricted-15/WhileDecr.c` | 64 | TRUE (0) | TRUE (0) | equal |
| termination | `termination-restricted-15/Loop-2.c` | 32 | FALSE_TERMINATION (1) | FALSE_TERMINATION (1) | none |
| valid-memsafety | `memsafety-ext3/scopes5.c` | 32 | FALSE_DEREF (1) | FALSE_DEREF (1) | none |
| valid-memsafety | `memsafety-ext3/scopes3.c` | 64 | FALSE_DEREF (1) | FALSE_DEREF (1) | none |
| valid-memsafety | `memsafety-ext3/derefInLoop1.c` | 32 | FALSE_DEREF (1) | FALSE_DEREF (1) | none |
| valid-memsafety | `memsafety-ext3/getNumbers3.c` | 64 | TRUE (0) | TRUE (0) | equal |
| valid-memsafety | `memsafety-ext3/scopes4-2.c` | 32 | FALSE_DEREF (1) | FALSE_DEREF (1) | none |
| valid-memcleanup | `verifythis/tree_max.c` | 64 | FALSE_MEMCLEANUP (1) | FALSE_MEMCLEANUP (1) | none |
| valid-memcleanup | `verifythis/tree_del_rec.c` | 32 | FALSE_MEMCLEANUP (1) | FALSE_MEMCLEANUP (1) | none |
| valid-memcleanup | `verifythis/tree_del_iter.c` | 64 | FALSE_MEMCLEANUP (1) | FALSE_MEMCLEANUP (1) | none |
| valid-memcleanup | `list-properties/simple-1.i` | 32 | FALSE_MEMCLEANUP (1) | FALSE_MEMCLEANUP (1) | none |
| no-data-race | `goblint-regression/05-lval_ls_05-glob_idx_rc.c` | 32 | FALSE_DATARACE (1) | FALSE_DATARACE (1) | equal |
| no-data-race | `pthread-atomic-qualifier/atomic-qual-control-int.c` | 64 | FALSE_DATARACE (1) | FALSE_DATARACE (1) | equal |
| no-data-race | `pthread-atomic-qualifier/atomic-qual-control-long.c` | 32 | FALSE_DATARACE (1) | FALSE_DATARACE (1) | equal |
| no-data-race | `goblint-regression/04-mutex_25-single_acc.c` | 64 | FALSE_DATARACE (1) | FALSE_DATARACE (1) | equal |
| no-data-race | `goblint-regression/05-lval_ls_07-glob_fld_rc.c` | 32 | FALSE_DATARACE (1) | FALSE_DATARACE (1) | equal |

Follow-up issues: none
