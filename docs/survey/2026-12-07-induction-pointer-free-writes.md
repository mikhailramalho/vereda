# Inductive step on SV-COMP hardness tasks (#34)

ESBMC proves 6,095 hardness tasks TRUE by its inductive step (SV-COMP
2027). On 20 of them, main with `--property unreach-call --k-induction
--max-k-step 3` gave 5 TRUE; 13 refused the step with "a loop transition
writing an object that may hold pointers" and 2 with "a loop transition
writing through a foreign callee pointer".

The tasks are a `while (1)` loop calling `updateVariables` and `step` over
scalar globals. clang turns `max(a, b)` over two globals into a phi of their
addresses feeding one load (`phi ptr [@var_1_11, ...], [@var_1_12, ...]`).
`holdsNoPointers` followed only getelementptrs from an object's address and
called every other user a possible pointer, so the phi made both globals
look like pointer holders. It now follows phis and selects like
getelementptrs: a pointer derived from the object reaches its bytes only
through them, and every use of the phi is checked as a use of the object, so
a pointer stored through the phi, the phi itself stored, or any unknown user
still classifies the object as holding pointers. LLVM's capture tracking
already passes through phis and selects, so `exposed` and
`provenanceCaptured` needed no change.

The wrapper tasks keep `T *var_Pointer = &var` globals that nothing writes,
and the callees read and write the variables through `load ptr
@var_Pointer`. The walker already took a pointer loaded in the loop body from
a fixed slot as a root: it reads the slot on a copy of the pre-state and
refuses if the havoc plan writes the slot. `loopWrites` refused the same load
in a callee because callee instructions have no binding in the loop's frame.
A load from a global slot needs none, so `loopWrites` now admits it as a
pointer root, and the walker accepts a callee load with the same slot test.
Any other foreign root, including a load from a getelementptr of a global or
a callee argument, is still refused.

Tests: `kinduction_global_phi_{safe,false}.c` and
`kinduction_callee_slot_{safe,false}.c` (the two shapes, UNKNOWN to
SUCCESSFUL, and their failing twins); `kinduction_phi_pointer_false.c`
stores pointers into integer locals only through a phi of their addresses,
and `kinduction_callee_slot_written_false.c` moves the pointer global a
callee writes through. Both stay UNKNOWN (their violations need 200
iterations). All run at `-m32` and `-m64` and natively under ASan and UBSan
(64-bit with clang, 32-bit with gcc, which has the i386 runtime).

Hardness sample (`--property unreach-call --k-induction --max-k-step 3`,
60 s, two at a time; every task expects TRUE):

| sample | binary | TRUE | UNKNOWN | TIMEOUT | wrong |
|---|---|---|---|---|---|
| 20 (seed 1, ESBMC-inductive) | main | 5 | 14 | 1 | 0 |
| 20 | fix | 20 | 0 | 0 | 0 |
| 200 (seed 2, any hardness) | main | 40 | 141 | 19 | 0 |
| 200 | fix | 190 | 0 | 10 | 0 |

On the 200, main refused the step on 175 tasks (155 pointer, 20 foreign
callee pointer); no run of the fix printed a refusal. 150 tasks went to TRUE, mostly at
k = 1 (median 0.5 s). Nine tasks time out with both binaries;
hardness_fillercode_filler_ps_ci_file-152 went from UNKNOWN in 14 s (main
refused the step and ran the base case to bound 3) to a timeout, because
the step at k = 1 now runs and its solve passes 60 s. The local times are
for diagnosis only; the perf box should time this.

Remaining: steps whose solve takes more than 60 s on the larger tasks
(operatoramount_amount500, the timeout above), and loops whose callees
dereference pointers under the default checks: `__vereda_check_deref`
counts as an external call in the loop, so the step is refused without
`--property unreach-call`.

Follow-up issues: #ISSUE1 (pointer checks block the step), #ISSUE2 (slow steps
on large hardness tasks).
