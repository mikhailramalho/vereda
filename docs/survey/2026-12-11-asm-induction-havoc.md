# Memory-writing inline asm in induction (#1494)

Starting point: 089e0120, origin/fix/1454-asm-byte-nops, including the
unmerged asm stack. No network, commits, or changes to that stack's BMC model.

The call audit and analysis/writes.cpp both required registerOnlyAsm. The
ordinary walker instead parses indirect outputs and memory clobbers, refuses
integer addresses and asm goto, and calls Memory::havocCall. An indirect output
writes its destination object. A clobber also follows pointer operands, globals
named in the text, external globals and outside memory. errno and locale state
have their existing opaque-call effects.

The write scan now records these roots, including roots in callees mapped to
actuals. Existing root invariance, recursion, allocation/lifetime and callee
capture checks apply. The call audit still rejects callbr; transfer markers
inserted by IR remain unsupported. The body uses the unchanged BMC effect and
retains its memory-safety and integer-address refusals.

For the header, use BMC's candidates and stored-pointer graph, but discard edge
guards and take the complete transitive union before touching memory. Field
storage includes its owner. Constant objects are followed and remain constant.
This finite union bounds arbitrary headers: ordinary scalar stores cannot add
pointer IDs; opaque asm can only redistribute IDs it received or reached. Other
pointer stores and copies remain refused. A varying/unbound root, or a loaded
root whose slot changes, remains refused. This is deliberately conservative;
it need not find every loop for which a tighter effect could be proved.

Header bytes are unconstrained, with independent provenance choices per byte
and object drawn from the union plus integer provenance. Sharing one selector
across all slots would omit headers holding different pointers simultaneously.
The provenance lambda registers a conservative edge summary for subsequent
opaque calls, copies and closure queries. The memory-level regression checks
mixed pointer IDs, forgetting an arrival's edge guard, closure after a BMC
havoc, and preservation of unrelated memory. Header havoc includes external
state and errno when a memory clobber requires it, and invalidates locale
knowledge. Uninitialized-byte checking remains refused: this effect does not
represent arbitrary initialization histories.

Six C regressions cover direct and transitive clobbers, an indirect output,
a named global, delayed violations before the next asm, and asm goto. Native
ASan+UBSan runs link a finite nondet harness (four true results then false).
Safe programs exit 0; violation programs abort in reach_error; asm goto exits
0 but is conservatively UNKNOWN to verification. Leak detection is disabled
because this environment cannot use ptrace. No sanitizer diagnostic occurs.

## Reproduction and task identities

IDs match #1434. The six #1494 tasks are 2–7, measured once as part of the
13-task union. YAML data models were checked: all are LP64, including names
beginning 32_. Input paths are relative to sv-benchmarks/c (replace .yml by .i).

| ID | Task YAML |
|---|---|
| 1 | `ldv-commit-tester/m0_drivers-net-myri10ge-myri10ge-ko--138_1a--7cb2521.yml` |
| 2 | `ldv-commit-tester/m0_drivers-net-slip-ko--108_1a--1b0b0ac-1.yml` |
| 3 | `ldv-commit-tester/m0_drivers-net-slip-ko--108_1a--1b0b0ac.yml` |
| 4 | `ldv-linux-3.4-simple/32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--firmware--google--gsmi.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml` |
| 5 | `ldv-linux-3.4-simple/32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--misc--vmw_balloon.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml` |
| 6 | `ldv-linux-3.4-simple/43_1a_cilled_ok_nondet_linux-43_1a-drivers--firmware--google--gsmi.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml` |
| 7 | `ldv-linux-3.4-simple/43_1a_cilled_ok_nondet_linux-43_1a-drivers--misc--vmw_balloon.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml` |
| 8 | `ldv-linux-4.0-rc1-mav/linux-4.0-rc1---drivers--block--skd.ko.cil.yml` |
| 9 | `ldv-linux-4.0-rc1-mav/linux-4.0-rc1---drivers--misc--sgi-gru--gru.ko.cil.yml` |
| 10 | `ldv-linux-4.0-rc1-mav/linux-4.0-rc1---drivers--scsi--sg.ko.cil.yml` |
| 11 | `ldv-linux-4.0-rc1-mav/linux-4.0-rc1---drivers--xen--xen-pciback--xen-pciback.ko.cil.yml` |
| 12 | `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-32_7a-drivers--misc--sgi-gru--gru.ko-entry_point.cil.out.yml` |
| 13 | `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-43_2a-drivers--xen--xen-pciback--xen-pciback.ko-entry_point.cil.out.yml` |

Both binaries use unreach-call.prp, -m64, --incremental-bmc --k-induction -v,
60 seconds per task via gnutimeout -s KILL, seven concurrent tasks at most.
CPU affinity is 60–79. The initial build uses the specified LLVM23/CMake/Ninja
configuration and shared dependency directory. No source changes occur during
final measurements. Capped diagnostics use --max-k-step 1 --dump-smt-only,
the same property/model and 60 seconds, six at a time; these bypass solving
and change inner-loop scheduling, so are reported separately.


## Results

| ID | Before: result; first refusal | After: result; first refusal |
|---|---|---|
| 1 (myri10ge) | timeout 60.005 s; none reached | timeout 60.007 s; none reached |
| 2 (slip -1) | timeout 60.006 s; none reached | timeout 60.006 s; none reached |
| 3 (slip) | timeout 60.005 s; none reached | timeout 60.008 s; none reached |
| 4 (gsmi 32_1) | timeout 60.007 s; none reached | timeout 60.007 s; none reached |
| 5 (balloon 32_1) | timeout 60.005 s; memory-writing/jumping asm step | timeout 60.010 s; unexplained pointer phi |
| 6 (gsmi 43_1a) | timeout 60.008 s; none reached | timeout 60.004 s; none reached |
| 7 (balloon 43_1a) | timeout 60.003 s; memory-writing/jumping asm step | timeout 60.011 s; unexplained pointer phi |
| 8 (skd) | timeout 60.004 s; none reached | timeout 60.007 s; none reached |
| 9 (gru 4.0) | timeout 60.007 s; none reached | timeout 60.004 s; none reached |
| 10 (sg) | timeout 60.009 s; none reached | timeout 60.009 s; none reached |
| 11 (xen 4.0) | UNKNOWN 4.327 s; integer-address asm (line 4916) | UNKNOWN 6.433 s; integer-address asm (line 4916) |
| 12 (gru 4.2) | timeout 60.007 s; none reached | timeout 60.009 s; none reached |
| 13 (xen 4.2) | UNKNOWN 23.996 s; allocation in loop or calls | UNKNOWN 33.808 s; allocation in loop or calls |

| ID | Capped diagnostic before: first refusal | Capped diagnostic after: first refusal |
|---|---|---|
| 1 | external call in loop | external call in loop |
| 2 | memory-writing/jumping asm step | external call in loop |
| 3 | memory-writing/jumping asm step | external call in loop |
| 4 | none reached | none reached |
| 5 | memory-writing/jumping asm step | none; step query emitted |
| 6 | none reached | none reached |
| 7 | memory-writing/jumping asm step | none; step query emitted |
| 8 | allocation in loop or calls | allocation in loop or calls |
| 9 | none reached | none reached |
| 10 | none reached | none reached |
| 11 | integer-address asm (line 4916) | integer-address asm (line 4916) |
| 12 | external call in loop | external call in loop |
| 13 | allocation in loop or calls | allocation in loop or calls |

The timed results are identical: 11 timeouts and two explicit UNKNOWNs, no
SUCCESSFUL or FAILED. Hence no conclusive answer changes, and no wrong answer
is observed. Task 13's first refusal is the allocation audit; its final UNKNOWN
is the integer-address hypercall asm at line 3454, in both binaries. Task 11
stops at that kind of asm at line 4916. The six #1494 tasks remain timeouts.
For balloon the timed first refusal moves past asm to an unexplained pointer
phi. Their capped diagnostics now emit a step query, which does not establish
a proof. Slip's capped first refusal moves from asm to an external call.
Gsmi 4/6 and tasks 9/10 reach no refusal within either 60-second diagnostic;
#1434's longer survey had seen asm-step refusal in gsmi, but this run cannot
establish its new first refusal. This is an explicit measurement limit.

Final ctest summaries (stable binary, no concurrent relinking):

```text
-I 1,,2: 100% tests passed, 0 tests failed out of 2113
Total Test time (real) = 120.27 sec
-I 2,,2: 100% tests passed, 0 tests failed out of 2113
Total Test time (real) = 105.22 sec
```

Five skips: interval_calls_contexts_safe and its run2, path_facts_late_branch,
and termination_pointer_phi_list_safe and its run2. Seven focused tests also
pass.


## Review follow-up: scalar stores and joins over header lambdas

The requested struct-array programs are kept as
induction_asm_symbolic_store_false.c and induction_asm_join_store_false.c.
Each has two RUN lines: the exact empty asm spelling and a harmless
movl $0, %eax with the same pointer input and memory clobber. IR preparation
removes an empty asm, so that spelling alone never tests the header lambda.
The register instruction survives and exercises the requested memory effect.
Both use bounded nondet indices and delay the reach-error check until the
third iteration, permitting step attempts at k=1 and k=2 before BMC fails.

Before and after this follow-up, both surviving-asm variants report
"Inductive step k = 1 inconclusive" and "Inductive step k = 2 inconclusive",
then FAILED at k=3. BMC alone also reports FAILED at k=3. The empty variants
are FAILED at k=3 too; their step is unavailable with "a loop transition
writing an object that may hold pointers". None prints "Proved by k-induction".
The C target's address is stored into h[0].p: the walker's exposed() capture
tracker treats the address capture by that store as exposure. Heap allocations
are also exposed. Thus this C shape's target is available in the exposed-only
fallback; these C cases did not establish a wrong proof.

A memory-level regression makes the target explicitly private with
allocate(..., exposed=false), stores its pointer in the root, applies header
havoc, then adds a symbolic scalar store or a join before loading the pointer.
It verifies that pointer==target is satisfiable and that opaque-call havoc
through that pointer can change the target. Before the fix the latter SAT
assertion fails: candidates() loses the private target. This confirms a
missing candidate even though the C capture policy masked it.

The root fix makes candidates() traverse provBelow at a lambda array leaf.
It conservatively follows every summary edge without index/source filters.
Explained arrays are visited as a DAG without the previous 256-array cutoff:
the same exposed-only fallback at that cutoff could discard private IDs in a
long explained chain. Truly unexplained arrays retain the previous fallback.
The existing candidates regression now has private IDs in a 300-store chain
and checks that unrelated objects remain untouched. Both memory regressions,
all original asm regressions and all four new C variants pass (12 focused
ctests). All eight C files were rebuilt and run natively with ASan+UBSan;
the two new files were also run with EMPTY_ASM. All violation cases abort in
reach_error, all safe cases exit 0, with no sanitizer diagnostics. The native
harness returns 0 for indices, true for the first 12 nondet-int calls, then
false, and implements __VERIFIER_assume. The join's extra nondet call still
permits reaching iteration three.


## Candidates through lambdas: wider check

The candidates() change runs for every pointer, not only around asm, so it
was measured beyond the driver tasks: the 1,198 Loops and Arrays
unreach-call tasks and the 1,682 valid-memsafety tasks at 30 s, against the
base of this branch (#1493). No answer was lost or became wrong; the only
changes were one TRUE and one FALSE more, each just under the limit. The
vereda suite passes (2,115 tests per half).

Follow-up issues: none. The driver tasks' remaining refusals (pointer phis,
external calls, allocation, other asm) are already tracked (#1408, #1440,
#1455).
