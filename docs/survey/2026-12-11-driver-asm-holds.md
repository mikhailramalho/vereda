# What holds the driver tasks after the asm stack (#1434)

Measured 2026-12-11 on `089e012037ab93f994404e1171e08e74926e07bd`, exactly
`origin/fix/1454-asm-byte-nops` (PR #1493). No verifier or test changes.
Ten tasks time out, three reach a further explicit asm refusal. None produces
SUCCESSFUL or FAILED. Passing the original asm site is not a proof that a
whole task is supported.

## Reproduction and task identities

Built from the top of the asm stack with #1454 (PR #1493).

The input is the 13 tasks of #1370 that stopped at inline asm. It already
contains sg, so no task needed adding. All thirteen YAML files specify LP64;
all runs use `-m64`, including filenames beginning `32_`. Task 11's original
list annotation says valid-memsafety; this survey deliberately uses
unreach-call for it too, as requested. Paths below are relative to
sv-benchmarks' `c` directory; replace `.yml` with `.i` for the input.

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

The timing run for each input was:

```sh
taskset -c 60-79 gnutimeout -s KILL 120 ./vereda.py \
  --clang <llvm-23>/bin/clang INPUT.i -m64 \
  --property-file <sv-benchmarks>/c/properties/unreach-call.prp \
  --incremental-bmc --k-induction -v
```

The front end adds `--unlimited-k-steps --k-step 2`. The final timing batch
has eight concurrent tasks, at most ten including diagnostic runs. An earlier
exploratory timing batch overlapped a dump batch; those timings are discarded.
Prepared IR for diagnostics comes from `--dump-ir-too --dump-dir`.

## Per-bound timing

Seconds printed by the verifier, not CPU seconds. `unfinished` means killed
in that phase at the 120-second process deadline; it does not mean zero time.
`—` means not entered. The deadline also includes compilation and preparation.
Walk times at later bounds are that bound's additional/repeated work.

| ID | k | Walk s | Solve s | Outcome at this bound |
|---|---:|---:|---:|---|
| 1 | 1 | unfinished | — | timeout |
| 2 | 1 | 74.164 | unfinished | timeout |
| 3 | 1 | 74.073 | unfinished | timeout |
| 4 | 1 | 31.286 | unfinished | timeout |
| 5 | 1 | 0.122 | 0.380 | base cut satisfiable |
| 5 | 3 | 0.334 | 26.248 | base cut satisfiable |
| 5 | 5 | 0.503 | 57.263 | base cut satisfiable |
| 5 | 7 | 0.700 | unfinished | timeout |
| 6 | 1 | 55.127 | unfinished | timeout |
| 7 | 1 | 0.124 | 0.538 | base cut satisfiable |
| 7 | 3 | 0.250 | 22.538 | base cut satisfiable |
| 7 | 5 | 0.368 | 8.082 | base cut satisfiable |
| 7 | 7 | 0.507 | unfinished | timeout |
| 8 | 1 | unfinished | — | timeout |
| 9 | 1 | unfinished | — | timeout |
| 10 | 1 | unfinished | — | timeout |
| 11 | 1 | 0.990 | — | UNKNOWN: asm refusal |
| 12 | 1 | 0.724 | 40.379 | base cut satisfiable |
| 12 | 3 | 28.988 | — | UNKNOWN: asm refusal |
| 13 | 1 | 0.828 | 2.522 | base cut satisfiable |
| 13 | 3 | 12.444 | — | UNKNOWN: asm refusal |

The completed slowest bound for task 5 is k=5 (57.263 s solving); k=7 is
unfinished. Task 7 spends the remaining approximately 87 s solving k=7.
For tasks 2/3 about 45 s remain after their 74 s walk; gsmi 4/6 leave about
88/64 s for solving. These are approximate deadline remainders, not solver
completion measurements. Tasks 1/8/9/10 never print a completed base walk.

## Loop locations and induction

`B` locations come directly from the timing run's satisfiable unwinding claim.
`P` locations are loops actually printed in a separate 12-second progress probe
using the prepared IR, `--no-incremental-bmc --unwind 1024 --dump-smt-only`.
P probes locate source work but have a different bound policy: they do **not**
establish the suspended loop/iteration of the incremental run. Incremental
BMC disables per-iteration printing. Where its walk never finishes, the exact
suspended loop remains unobserved; calling the P loop the measured bottleneck
would overstate the evidence.

| ID | Loop/function and input source line | Step in timing run; additional diagnostic evidence |
|---|---|---|
| 1 | P `myri10ge_tx_done:7823` (transmit-completion ring) | Not reached; capped dump refuses external call in loop |
| 2, 3 | P `slip_receive_buf:5887` (receive bytes) | Not reached; capped dump refuses memory-writing/jumping asm |
| 4 | P `utf16_strlen:3737` (512-character limit) | Not reached; capped dump refuses memory-writing/jumping asm |
| 5 | B `main:5007` (LDV event loop) | Refused at k=1: memory-writing/jumping inline asm |
| 6 | P `utf16_strlen:3553` (512-character limit) | Not reached; capped dump refuses memory-writing/jumping asm |
| 7 | B `main:4762` (LDV event loop) | Refused at k=1: memory-writing/jumping inline asm |
| 8 | P `skd_cons_skmsg:13525` (request construction) | Not reached; capped dump refuses allocation in loop or calls |
| 9 | P `ldv_seq_operations_seq_instance_7:25947` (callback sequence) | No step reached, even in capped dump |
| 10 | P `sg_remove_device:10033` (open-file list traversal) | No step reached, even in capped dump |
| 11 | No completed cut; refusal in `HYPERVISOR_physdev_op:4916` | Not attempted |
| 12 | B `main:5783` (LDV event loop) | Refused at k=1: external call in loop |
| 13 | B `main:5759` (LDV event loop) | Refused at k=1: allocation in loop or calls |

No run reached an inconclusive **solver result for the inductive step**.
The reported base cuts are satisfiable unwinding obligations, not counterexamples
to reach-error. The step audit in `src/walker/walker.cpp` still requires
`ir::registerOnlyAsm` and throws for the memory-writing asm admitted by the
base walker; thus #1454 does not make those induction steps available.
For steps not reached in the timing run, the capped-dump refusal describes a
separate run, not an assumption that induction would have proved the task.

## Slow-bound construction and query evidence

Dump-only checks do no solving. For matching first-bound dumps use the same
property/data model, `--incremental-bmc --k-induction --k-step 2`,
`--max-k-step 1025 --dump-smt-only --dump-ir-too --dump-dir DIR`, 120 s.
The 1025 cap leaves `maxBoundedUnroll=1024`, the same value as the property
file's unlimited timing run. Earlier dumps capped at k=1 set that value to
zero and therefore are explicitly marked **capped diagnostics**, not the full
first-bound query. For vmw_balloon, dumps through k=7 use max-k-step 7;
these preserve the observed event-loop bounds but may differ in inner-loop
scheduling. Task 12's slowest bound is k=1; its later k=3 refuses before a dump.
Tasks 11/13 refuse before their final-bound dump too.

| ID | k | Dump regime | Bytes | ITE | select | store |
|---|---:|---|---:|---:|---:|---:|
| 1 | 1 | capped diagnostic | 12,866,390 | 147,840 | 22,291 | 19,363 |
| 2 | 1 | matching | 167,965,079 | 658,216 | 504,732 | 646,716 |
| 3 | 1 | matching | 167,936,766 | 658,140 | 504,465 | 646,716 |
| 4 | 1 | matching | 16,943,326 | 238,314 | 152,355 | 30,094 |
| 5 | 5 | through k=7 | 4,012,566 | 15,996 | 10,508 | 16,415 |
| 5 | 7 | through k=7 | 5,425,927 | 22,788 | 13,906 | 22,023 |
| 6 | 1 | matching | 14,672,608 | 247,151 | 125,405 | 14,538 |
| 7 | 7 | through k=7 | 3,940,235 | 14,643 | 8,554 | 16,968 |
| 8 | 1 | capped diagnostic | 22,304,786 | 478,193 | 9,054 | 35,735 |
| 12 | 1 | through k=3 | 792,496 | 748 | 220 | 4,653 |
| 13 | 1 | capped diagnostic | 2,605,985 | 3,204 | 808 | 15,076 |
| 1, 8, 9, 10 | 1 | matching | unfinished within 120 s | — | — | — |
| 11 | 1 | refusal before dump | — | — | — | — |
| 12, 13 | 3 | refusal before dump | — | — | — | — |


Sizes are bytes of serialized SMT-LIB, and operator counts are syntactic
occurrences including shared definitions, not bit-blasted clauses or unique
DAG nodes. These are QF_ABV formulas: byte contents, provenance, address/base
choices and state joins dominate, rather than one large arithmetic recurrence.
A large ITE count alone does not prove the time is spent joining memory.

Short `perf` software-clock samples of the same prepared IR distinguish the
construction costs below. Early samples include preparation; late samples for
1/8/9/10 start after 20 s and cover 8 s of walking. Percentages are approximate
inclusive sample fractions and must not be added. Late samples used one core
(79), shared between four probes. Initial perf attempts with too-large buffers
failed; some early recordings required their complete event-record prefix's
length to be restored after bounded termination. Late recordings finalized
normally; conclusions about joins use the late/usable recordings, not failed
profiling attempts. ptrace/gdb was unavailable.

| ID | Evidence for what makes the slow bound expensive |
|---|---|
| 1 | Late sample: `havocCall` 32%, pointer-closure `pointers` 28%, `Terms::shapes` 31%; guarded loads and repeated range simplification. k=1 capped walk is only 16.502 s versus unfinished unlimited walk, so eager walking past the nominal bound materially changes work; the exact responsible incremental loop is not isolated. |
| 2, 3 | Early sample: `Memory::readArrays` 68–70%, copy/writeRange reduction about 66%, `Memory::ite` about 26%; definite byte-copy/array-read and join work. Capped k=1 walk 38.935/41.849 s, ordinary k=1 74.164/74.073 s; capped symbols 418, ordinary 701. The matching dump is about 168 MB versus 6.4 MB capped: roughly 26 times the serialized query, including about 647,000 stores instead of 4,717. |
| 4, 6 | Large select/store/ITE query after a 31/55 s walk. Samples contain pointer-closure havoc and range/shape work. The UTF-16 progress probe reaches 512; that does not prove 512 iterations were necessary to the property or were actually unrolled in incremental k=1. |
| 5, 7 | Walking remains below a second per bound while solving grows to tens of seconds. Only four checks per bound. Dumps grow with the number of callback histories and contain thousands of byte-array stores/selects/ITEs. Refused asm induction leaves BMC exploring the unbounded event loop. |
| 8 | Late sample: `memoryFunction` 38%, `setBytes`/`writeByte` 35%; bulk initialization through guarded destinations dominates this window. Earlier preparation interval analysis is 29% inclusive. The 22 MB capped formula has 478,193 ITEs. No evidence that memory joins alone dominate. |
| 9 | Late sample: `havocCall` 29%, pointer/load/range expansion; `Memory::ite`/`merge` about 2%. Unknown paravirt targets repeatedly induce pointer-closure havoc. No finished dump within the budget, including max-k-step 1. This is primarily walking, not a measured large final solver query. |
| 10 | Late sample: `Memory::candidates` and `load` 36%, `Terms::assumed` 46%, shape/range work; `havocCall` 4%. The progress probe reaches 512 traversals of `sg_remove_device`'s symbolic list. No completed dump, even capped at k=1. Do not interpret this as solver time or assume the list is irrelevant. |
| 11 | Stops in under four seconds at the hypercall asm: a pointer-width integer input with a memory clobber is refused. No final query to solve. |
| 12 | k=1 solve 40.379 s, walk 0.724 s; short sample puts 42% self time in SAT propagation. k=3 then stops at `__arch_hweight64:4005`, whose asm calls defined `__sw_hweight64`. |
| 13 | k=1 solve 2.522 s, k=3 walk 12.444 s before hypercall refusal at line 3454. Its slowest entered bound ends in unsupported asm, not an inconclusive solver answer. |

## Groups by first obstacle and mechanisms needed

1. **Guarded memory construction before a usable base query:** 1, 8, 9, 10.
   Subdivide rather than treating every walk timeout as a loop problem:
   unknown-call/asm pointer-closure havoc and repeated range evaluation (1/9),
   guarded bulk writes (8), and symbolic object candidate/load expansion (10).
   A fix needs exact reuse or a compact representation of these operations,
   including snapshots, rollback, provenance and aliases. Deferring/object-aware
   joins (#1221, `2026-12-09-eager-heap-joins.md`) is an adjacent mechanism, not
   demonstrated to fix the havoc/load cases. Repeated range-query work resembles
   #1257 (`2026-12-09-range-walk-node-budget.md`); neither reference establishes
   coverage for pointer-closure caching. No exact existing issue for that
   mechanism was found in the survey text. Avoid treating this as permission
   to restrict an opaque call's writes or discard pointer candidates.

2. **Byte copies/joins plus an expensive first solve:** 2 and 3.
   The matching 168 MB queries versus capped 6.4 MB queries also identify eager expansion as a major multiplier at the same nominal k=1. A fix needs deferred/compact guarded byte copies and reads through joined
   arrays, plus less repeated fact/range reduction. #1221 matches the join
   representation direction; #1257 matches repeated range work, but neither
   survey promises this exact driver case. A smaller SMT spelling is not enough
   unless it preserves sharing and is measured with the incremental solver.
   Their unavailable asm step is a second obstacle.

3. **Large memory-array first-bound solver query:** 4 and 6.
   A fix needs an exact string/scan effect or improved guarded-memory query
   construction, with checks and early exits preserved. The 512-character
   diagnostic loop suggests a target for a summary, but this survey has not
   established a property slice that may safely omit it. #1325's folded-loop
   scheduling and #1221's join work are related, not an existing UTF-16 summary
   fix. No specific open UTF-16 summary issue was found. Step support for
   memory-writing asm is separately needed if induction is to replace BMC.

4. **Unbounded event loop left to BMC by refused induction:** 5 and 7.
   A fix needs a sound inductive write/effect model for fall-through asm,
   including havoc of pointer-bearing reachable memory from arbitrary header
   states, and invariants sufficient for the callback sequence. #377
   (`2026-12-06-callee-loop-write-roots.md`) tracks pointer-containing havoc;
   #1408 (`2026-12-10-kinduction-callee-locals.md`) tracks external-call steps.
   They are plausible parts, not evidence of an issue specifically covering
   asm induction. #912's VMware register commands are related asm modeling,
   not a remedy for this blanket step refusal. No exact asm-induction issue
   found; #1434 identifies the gap here. Merely deleting the refusal is unsafe.

5. **A further unsupported asm:** 11, 12, 13 (12 first also pays a hard solve).
   For xen, support requires sound address-exposure/provenance handling of
   pointer-width integer arguments before a memory clobber can be admitted.
   The safety restriction is described under #1444 in
   `2026-12-10-asm-memory-havoc.md`; #1454 only accepts NOP data. For gru 4.2,
   support requires representing the in-program asm call and its outputs,
   rather than silently allowing the call: #1421/#1400 document that boundary.
   These are related existing issue numbers; the local documents do not prove
   those issues remain open or cover the additional required mechanisms.
   Once the asm is supported, task 12 still has #1408's external-call step
   refusal; task 13 still has allocation/capture restrictions (#1108/#1407).

Issue matches above are inferred only from `rg` over `docs/survey`, as requested.
No online issue-state check was possible. Refusal removal, timeout-based
switches, narrowing nondeterminism and declaring loops irrelevant would not
be justified by these measurements.

## Validation and limits

No verifier change; the vereda suite passes.

The remaining measurement gaps are the exact suspended incremental loop on
unfinished walks and the size of formulas never finished in 120 s, especially
9/10. Progress probes expose candidate loops and profiling identifies concrete
memory mechanisms; neither proves a loop may be removed from reach-error's
cone of influence. No memory-join redesign, solver ablation or speculative
asm semantics was introduced to obtain a result.

Follow-up issues: #1494 (memory-writing asm in the inductive step, groups 2 to 4). Group 5's xen asm is #1455; the join representation of groups 1 and 2 is #1221, and repeated range work #1257.
