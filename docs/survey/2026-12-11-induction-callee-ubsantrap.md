# Admit sanitizer traps in induction callees

Issue #1469. LLVM 23 gives `llvm.ubsantrap` an inaccessible-memory write.
`Walk::inductionCalls` used that LLVM effect to refuse callees containing checked
arithmetic. The walker instead emits the trap guard as a property check and
returns false, ending that execution path without changing modeled memory.
Admitting this intrinsic therefore preserves the arbitrary-state transition.
The check uses the normal call frame and `assertion`/`claim` machinery; it is
not skipped during the inductive step.

The intrinsic dispatch has only one intrinsic modeled as a property check:
`llvm.ubsantrap`. `llvm.trap` terminates a path without issuing a property check;
no additional check intrinsic needs admission. Existing assume, debug and memory
intrinsic treatment is unchanged. Lifetime and other unmodeled memory effects
remain refused, with the intrinsic name now included in both call-audit refusals.

The measurement exposed the same classification omission in
`analysis::writesNothing`: the write audit could still reject the trap after the
call audit admitted it. The existing no-write list now includes exactly
`llvm.ubsantrap` as well. No transition or memory mechanism was added.

The original issue program is proved at bound one in both data models. A second
regression starts at INT_MAX - 4 and calls the increment helper while a nondet
condition holds. Its first step is inconclusive, and the base case reports
FALSE_OVERFLOW at bound five. With max-k-step two it remains UNKNOWN, with one
step check and inconclusive steps at both bounds. This checks that admitting the
callee does not drop its trap property. A third regression moves the increment
to a global in the callee, exercising the write audit too.

All new C tests were compiled and executed with clang 23 AddressSanitizer and
UBSan, with nonrecovering diagnostics. A separate native definition of the
VERIFIER nondet builtin returns 1000. Both safe programs exit zero; the false
program reports signed overflow in step and exits one. Leak detection was
disabled because LeakSanitizer cannot perform its ptrace exit inspection here;
AddressSanitizer and UBSan remained enabled.

## Measurement method

Used the permitted sample route rather than running all 8,149 tasks. In task-list
order, read each YAML with a no-overflow property and one available C input
(including preprocessed .i). Strip comments and find function definitions and
loop keywords with regular expressions; retain a task when a locally defined
non-main function has a call-shaped occurrence after a loop keyword. This is a
textual candidate filter, not a parser or a claim that every candidate has a
callee inside its loop. Stop at 200.

Screen main from x-1386 with its own vereda.py, clang 23, no-overflow.prp,
--incremental-bmc --k-induction --max-k-step 2, 10 seconds per task, at most 20
concurrent jobs. Four of 200 have this first refusal. This is a sample count,
not a population estimate. No screening verdict contradicts task metadata.
Rerun these four with each worktree's binary and front end, each task's data
model, the same property and induction flags without a max-k-step override,
30 seconds per task, at most 20 jobs. Controllers and children use CPUs 40-59.
Raw logs and JSON are in /tmp/1469-results and the controller is
/tmp/1469-measure.py for local review.

| Task | Expected | Main (seconds) | Changed (seconds) | First refusal after change |
| --- | --- | --- | --- | --- |
| ArraysWithLenghtAtDeclaration.yml | True | SUCCESSFUL (0.171) | SUCCESSFUL (0.184) | none |
| HarrisLalNoriRajamani-2010SAS-Fig3-alloca.yml | True | timeout (30.012) | SUCCESSFUL (0.153) | none |
| rec_malloc_ex1.yml | False | FAILED (0.249) | FAILED (0.213) | [INFO] Inductive step unavailable: unsupported: k-induction with an external call in the loop |
| data_structures_set_multi_proc_trivial_ground.yml | True | SUCCESSFUL (4.066) | SUCCESSFUL (4.092) | [INFO] Inductive step unavailable: unsupported: a loop transition writing an object that may hold pointers |

All returned answers match task metadata. HarrisLalNoriRajamani changes from
a 30-second timeout to a correct proof; the other three answers are unchanged.
The external call and pointer-containing-object refusals require different
modeling and remain outside this change.

Suggested commit message (no commit made):

```text
Admit sanitizer checks in induction callees

LLVM 23 describes llvm.ubsantrap as writing inaccessible memory, but the
walker emits a property check and ends its path without a modeled write.
Admit llvm.ubsantrap in both the induction call audit and the loop write
audit; it is the only intrinsic dispatched as a property check. Name the
intrinsic in remaining call-audit refusals and cover safe and overflowing
callees, including a callee that updates global memory.
```

## Over all no-overflow tasks

Over all 8,149 no-overflow tasks at 30 s (each task's data model,
--incremental-bmc --k-induction, against origin/main 4efb5fc4) the change
answers 20 more tasks correctly and loses none, with no wrong answer.
trex02-1, trex02-2 and both HarrisLalNoriRajamani Fig3 tasks are now proved
in about 0.2 s; most of the other gains are nla-digbench-scaling tasks
answered in 17 to 30 s, close to the limit.

Follow-up issues: none. External calls and objects that may hold pointers
still refuse the step, as tracked by #1408 and #1440.
