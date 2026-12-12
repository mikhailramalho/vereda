# LDV simple drivers: the remaining induction-step boundary (#1373)

The twenty-task sample contains nineteen expected-true unreach-call tasks and
one expected-false task, usb-storage. All twenty time out at 60 seconds in both
passes. Seven refuse malloc in the inductive step, four refuse a foreign callee
write pointer, two refuse a stack allocation, and one refuses an unexplained
pointer phi. Five never finish the first base solve and one never finishes the
first base walk. Malloc is the largest individual cause. Work on malloc in the
step, #1108 and #1440, is postponed.

## Sample and method

The December 10 Vereda table from run 48519044651 intersects the December 9
ESBMC unreach-call Linux64 XML from run 48352295211 in 439 ldv-linux-3.4-simple
tasks answered by ESBMC and left TIMEOUT (387), OUT OF MEMORY (47), or unknown
(5) by Vereda. This cohort does not reconstruct the original 522-row attachment.
The rows were sorted by YAML name, retaining the first row for each driver
path. The sample takes zero-based positions floor(i*244/19), i=0..19, among the
245 distinct drivers. Selection preceded verification and stayed unchanged
for the repeat.

Every YAML specifies LP64 and unreach-call.prp. Each run uses its specified
input and property file, with -m64 --incremental-bmc --k-induction and a
60-second KILL timeout that includes compilation. No additional memory limit
is imposed. The observed -9 exit is the deadline's SIGKILL, not evidence of
out-of-memory failure. Both passes use the same verifier implementation; the
repeat follows the addition of the regression tests. Timings and final bounds
are guides, rather than evidence of a performance change.

The [asm survey](2026-12-10-ldv-linux-3.4-simple.md) and
[private-local survey](2026-12-10-kinduction-callee-locals.md) describe earlier
restrictions. The measured version also includes subsequent integer-address,
assembly and external-call handling.

## Findings

The driver performs the base case before the inductive step. A refused step
remains unavailable while incremental base checking continues. All fourteen
observed refusals occur at k=1. Thirteen tasks refuse before a step solve.
Task 10, vmw_balloon, first solves one loop step: its logged walk is 0.560
seconds and solve is 0.000 seconds, rounded. It prints
`Inductive step k = 1 holds`, then refuses another required step because of an
unexplained pointer phi. Every unretired loop needs a holding step, so this
partial result is not a whole-program proof.

A missing refusal in a first-base timeout does not establish that a later
audit would accept the task. No task has an inconclusive step SMT query or an
unfinished step solve, and no memory failure is observed. Every task retains
its first blocker in the repeat. Memory figures below are the largest
completed-phase log figures, not independently measured peaks or the
interrupted phase's RSS.

## Causes

| First blocker / unfinished phase | Before IDs | Before | After IDs | After |
|---|---|---:|---|---:|
| Heap allocation: malloc refused | 1, 5, 7, 13, 15, 16, 20 | 7 | 1, 5, 7, 13, 15, 16, 20 | 7 |
| Foreign callee write pointer refused | 3, 4, 8, 17 | 4 | 3, 4, 8, 17 | 4 |
| Stack allocation refused | 2, 12 | 2 | 2, 12 | 2 |
| Unexplained pointer phi refused | 10 | 1 | 10 | 1 |
| Base solve unfinished at k=1 | 6, 11, 14, 18, 19 | 5 | 6, 11, 14, 18, 19 | 5 |
| Base walk unfinished at k=1 | 9 | 1 | 9 | 1 |

Exact refusal messages, after `unsupported:`:

| Code | Message |
|---|---|
| H | `k-induction with an external call in the loop: malloc` |
| F | `a loop transition writing through a foreign callee pointer` |
| S | `k-induction with allocation in the loop or its calls` |
| P | `a loop transition with an unexplained pointer phi` |

B and W have no observed step refusal: B stops in the base solver; W stops in
the base walker. Inconclusive steps, unfinished step solves, and observed
memory failures each have count zero in the baseline. Task 10 has one completed
holding step before its pointer-phi refusal; it is not inconclusive at every k.

## Every sampled task, before and after

All paths are relative to the benchmark C directory, in ldv-linux-3.4-simple.
Construct the YAML basename from family prefix + driver + suffix:

| Family | Prefix |
|---|---|
| A | `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--` |
| B | `32_7_cilled_const_ok_linux-32_1-drivers--` |
| C | `43_1a_cilled_ok_nondet_linux-43_1a-drivers--` |

Suffix: `.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml`.
Every YAML explicitly selects its same-basename `.i` input. T means a 60-second
SIGKILL with no verdict; solve/walk identify the interrupted base phase and
its last started k. The cause column records the first blocker, independently
of the later base phase. The seconds columns include the timeout/controller
return overhead. Log MB is the largest reported completed-phase memory value;
— means no phase memory figure was emitted.

| ID | Family / driver | Expected | Cause before/after | Before: result, phase@k | s | Log MB | After: result, phase@k | s | Log MB |
|---:|---|---|---|---|---:|---:|---|---:|---:|
| 1 | A / acpi--container | true | H/H | T, solve@7 | 60.01 | 191 | T, solve@9 | 60.01 | 1053 |
| 2 | A / block--paride--kbic | true | S/S | T, solve@3 | 60.01 | 305 | T, solve@3 | 60.01 | 312 |
| 3 | A / hid--hid-chicony | true | F/F | T, solve@3 | 60.01 | 96 | T, solve@3 | 60.01 | 96 |
| 4 | A / hid--hid-sunplus | true | F/F | T, solve@3 | 60.01 | 54 | T, solve@5 | 60.01 | 517 |
| 5 | A / input--misc--ab8500-ponkey | true | H/H | T, walk@31 | 60.01 | 3826 | T, solve@31 | 60.01 | 4514 |
| 6 | A / input--touchscreen--cyttsp_spi | true | B/B | T, solve@1 | 60.02 | 97 | T, solve@1 | 60.00 | 98 |
| 7 | A / leds--ledtrig-gpio | true | H/H | T, solve@37 | 60.01 | 1255 | T, walk@41 | 60.00 | 1413 |
| 8 | A / media--dvb--dvb-usb--dvb-usb-nova-t-usb2 | true | F/F | T, solve@3 | 60.01 | 621 | T, solve@3 | 60.01 | 622 |
| 9 | A / media--video--zoran--zr36016 | true | W/W | T, walk@1 | 60.01 | — | T, walk@1 | 60.01 | — |
| 10 | A / misc--vmw_balloon | true | P/P | T, solve@3 | 60.02 | 155 | T, solve@3 | 60.01 | 156 |
| 11 | A / net--phy--broadcom | true | B/B | T, solve@1 | 60.01 | 77 | T, solve@1 | 60.01 | 77 |
| 12 | A / platform--x86--intel_menlow | true | S/S | T, walk@13 | 60.01 | 2599 | T, walk@13 | 60.01 | 2600 |
| 13 | A / rtc--rtc-ds3234 | true | H/H | T, walk@47 | 60.01 | 2475 | T, solve@55 | 60.00 | 3649 |
| 14 | A / scsi--qlogicfas408 | true | B/B | T, solve@1 | 60.01 | 147 | T, solve@1 | 60.01 | 148 |
| 15 | A / staging--iio--meter--ade7854-i2c | true | H/H | T, walk@169 | 60.00 | 1616 | T, walk@205 | 60.00 | 2265 |
| 16 | A / usb--misc--cypress_cy7c63 | true | H/H | T, solve@23 | 60.01 | 683 | T, solve@25 | 60.01 | 785 |
| 17 | A / usb--storage--ums-sddr55 | true | F/F | T, walk@89 | 60.01 | 428 | T, walk@105 | 60.00 | 470 |
| 18 | B / usb--storage--usb-storage | false | B/B | T, solve@1 | 60.01 | 839 | T, solve@1 | 60.00 | 852 |
| 19 | C / media--dvb--dvb-usb--dvb-usb-az6027 | true | B/B | T, solve@1 | 60.01 | 247 | T, solve@1 | 60.01 | 250 |
| 20 | C / w1--masters--ds2490 | true | H/H | T, walk@75 | 60.01 | 412 | T, solve@89 | 60.01 | 568 |

## Regression evidence

The regression tests use the unreach-call property and a nondeterministic callback
dispatcher retaining a list across iterations. The callback checks the previous
head's value, so a later invocation observes the retained heap.
`kinduction_ldv_retained_heap_safe.c` keeps its state at seven, but returns
UNKNOWN through bound four with the malloc refusal before and after. This
records the conservative boundary while #1440 is postponed. Once the heap
mechanism exists, the expectation should become an induction proof.

The FAILED twin writes eight on the eighth successful callback and reaches
main's reach_error at bound eight, before and after the change. Both versions
first refuse the malloc step at k=1. The test checks that refusal leaves later
base-case exploration active. Both programs use verifier nondeterminism,
reach_error and standard C allocation; no undefined ordinary function supplies
a summary.

Both C files compile natively with Clang 23, ASan and UBSan, with sanitizer
recovery disabled. A separate harness supplies twelve callbacks and defines
reach_error to exit one. The safe program exits zero, the false program reaches
reach_error and exits one, and neither emits an ASan/UBSan diagnostic. These
concrete executions are a cross-check, not a proof of universal safety.

The LLVM 23 build succeeds. The two CTest halves report zero failures out of
2,444 and 2,443 entries, with five skips each. The two final regression entries
also pass a focused run.

The timeout tasks remain unresolved, including the expected-false usb-storage
task. This fixed sample does not estimate all 522 original failures, and the
completed-phase memory figures cannot rule out greater memory use during an
interrupted phase.

## Heap design

Malloc support in the step (#1108 and #1440) is postponed. The following
reasoning describes what a sound implementation must establish.

`Walk::inductionCalls` explicitly refuses malloc, calloc, realloc and free as
external calls in a loop. The similar allocation diagnostic without a function
name concerns a captured or nonstatic LLVM stack allocation instead. These
are distinct first blockers; admitting private callee stack objects does not
establish a heap abstraction.

`Walk::anyIteration` starts from the first header arrival, replaces carried
values and havocs known written objects. `Memory::allocate` selects an object
identity from the size of its finite object table. Object size, existence,
kind, address layout and lifetime checks depend on that table. Fresh bytes
and pointer values do not manufacture metadata for objects allocated by
arbitrarily many earlier iterations.

The sampled acpi/container driver gives a concrete persistent allocation:
`acpi_container_add` calls kzalloc and stores the result in the device's
private-data field. `acpi_container_remove` subsequently retrieves and frees
it. The nondeterministic dispatcher can call either callback repeatedly.
The allocation is neither a private callee stack local nor an allocation
proved to disappear before a backedge. CIL also expresses the device-field
access through integer address arithmetic, which can become a subsequent
footprint blocker after allocation support is added.

Removing the call-audit restriction would leave entry object identities and
liveness in an allegedly arbitrary header. An induction proof from that
state would not cover all reachable headers. A fresh SMT name or fresh finite
object number is insufficient. Ignoring failed allocations, retaining only
the most recent allocation, assuming callback ordering, or bounding the heap
by the current k would restrict the program rather than prove it.

A general solution needs an arbitrary prior heap domain and its metadata:
size, alignment, existence, liveness, initialized bytes, pointer provenance
and reachable edges. Header pointer values must range over that domain as
well as the fixed objects that predate the loop. Allocation extends the
current domain with a fresh identity, including freshness against every
prior object and earlier allocations in the same step. Numeric addresses
need separate semantics: freed storage may be reused without reusing object
identity. Allocation failure, size overflow and resource assumptions must
match the ordinary allocation model.

Free must update liveness on every relevant path, while preserving dangling
identity and address observations. Realloc needs its ordinary failure,
copying, lifetime and address behavior. The transition must preserve checks
inside callbacks, assumed iterations and the final checked iteration, plus
initialization, loop exits and suffix obligations. Header coverage and a
simulation argument are prerequisites to enabling any of these operations.
This requires changes to memory representation, write-footprint analysis,
induction-header construction and call auditing.

A candidate representation is a symbolic domain predicate D(object) with
metadata arrays indexed by identity and byte/provenance arrays indexed by
identity and offset. Fixed entry objects constrain their corresponding rows;
prior callback objects have arbitrary rows subject to the heap contract.
Successful allocation chooses f with not D(f), updates D to include f, and
initializes only f's metadata and byte-initialization rows. Failure preserves
the old state. Free updates the selected live row without deleting its identity.
Freshness must concern D, not only the finitely materialized rows. Address
layout may require a separate abstraction or quantified consistency argument;
existing finite-table layout constraints do not provide it. Every metadata
query and pointer-footprint validation must handle a symbolic prior identity,
including objects reached through a retained object's fields. Choosing an SMT
encoding that preserves that simulation contract is part of the new mechanism,
not a fact established by byte havoc.

A narrower alternative is a proved lifetime summary for allocations that
cannot survive an iteration. Such a proof must cover pointer and integer
address escape, captured arguments, every return/exit, allocation failure,
free and observable address reuse. The sampled retained device-private data
and the retained-list regression do not satisfy that restriction. This
alternative therefore would not discharge the general cause observed here.

Follow-up issues: #1108 and #1440 (malloc in the step, postponed), #1585 (writes through a foreign callee pointer), #1586 (base case unfinished at k = 1), #1587 (stack allocation and an unexplained pointer phi).
