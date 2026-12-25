# What the repeated-state audit refuses, and what it now accepts

The non-termination check "repeated loop-header state" (ESBMC's
`goto_recurrent_state`) is only switched on for a program that passes two
audits: one of the input IR, before any pass, and one of the prepared IR. A
comparison with ESBMC on 24 termination tasks showed 16 that Vereda refused and
ESBMC answered. This note says why each was refused, which refusals were
dropped and why that is sound, and what the audits refuse on every
expected-false termination task of sv-benchmarks.

## The audit now says why

Both audits print one line when they refuse, with the reason, the operation and
its place:

    [INFO] Repeated-state audit refused the input: local read before it is written (alloca in m_run at ...)
    [INFO] Repeated-state audit refused the prepared program: undef or poison operand (br in main at ...)

"input" is the last of the input audits, the one that also takes checked
arithmetic.

## What is accepted now

Each change was applied and tested alone. The soundness argument is the same
for all: the claim "this state repeats, so this run is infinite" needs every
run the walker walks to be a run of the program. The input audit admits only
operations that are total, so every pass keeps the program's runs; the
prepared audit checks that the walker reads each remaining operation exactly.

**A global `_Bool`.** Clang loads it with `!range [0,2)` and `!noundef`. The
exception that existed for a private stack slot now covers a global whose
initialiser is 0 or 1 and whose every use in the module is a whole-byte load,
or a store of a constant 0 or 1 or of a `zext i1`. No other access exists, so
the byte is always 0 or 1 and the promise holds. A global whose address is
stored, passed or cast is still refused
(`termination_lasso_global_bool_alias_safe.c`), and so is a volatile one.

**Blocks behind a branch on a constant.** `nomsg != nomsg && ...` folds to
false and InstCombine fills the dead arm with poison behind `br i1 false`. The
prepared audit followed both arms of every branch. It now follows only the
taken arm of a branch on a constant, as the walk does, and skips a phi input
that comes from a block no run enters. A fold to a constant is exact, because
the input had no operation whose result a pass may assume. A branch on poison
or on a value is still followed on both sides.

**A program's own function with a C library name.** The input audit refused a
defined function by name alone. It now asks LLVM's library table with the
function's type, which is what the simplifier does: a `void read(void)` is not
the library's `read`, so no pass answers a call to it by name or emits a call
to it. A function with the library's own type is still refused
(`termination_lasso_call_libname_unknown.c`, a `toascii` with a side effect).

**An integer local read before it is set.** Vereda gives such a local one
arbitrary value: `nondetLocals` stores a nondeterministic value right after
the `alloca`, before any pass could read `undef`. The audit now accepts a load
that finds an integer local never written since the function was entered. It
still refuses a load that may see a value written in a lifetime that has
ended (the tests `nontermination_*_stale.ll` keep their UNKNOWN), a `_Bool`
local (its range promise does not hold for an arbitrary byte), and pointers.
For the dataflow the lifetime states are now a set (dead, never written,
written, stale) instead of three ordered values. Strict C calls such a read
undefined when the local's address is never taken; the sv-benchmarks labels
and ESBMC read an arbitrary value, and a run with one fixed value is one of
the runs C allows when the value is merely indeterminate. A fresh value per
function activation is an input like any other: repeating the same choices
repeats the cycle.

**Poison on the edges of a moved phi.** FixIrreducible moves the phis of a
loop's entry blocks to a new header and gives them poison on the edges that do
not lead to their uses. The prepared audit refused any poison operand. It now
accepts poison or undef as the incoming value of an integer phi. The walker
reads it as a fresh value each time the edge is taken. Replacing poison by any
value is a refinement, so each run walked is still a run of the prepared
program; the argument does not need the value to be unused. Poison as the
operand of any other operation is refused as before.

**freeze.** `freeze x` is `x` when `x` is not poison, and no admitted operation
gives poison. The walker reads it as its operand. `freeze poison` is refused.

The same audit also gates the distinct-states constraint of k-induction, so
these programs get that constraint too. The argument is the same: it needs
the walk to be exact, nothing more.

## Checks

Twin programs (one that ends, one that does not) for each change, at `-m32`
and `-m64`, are in `tests/vereda/termination_lasso_{global_bool,
constant_branch,own_read,unset_local,moved_phi,freeze}_*`. The C twins were also run natively under ASan and UBSan with fixed inputs:
the terminating ones exit, the others are still running after two seconds,
none reports an error (the sanitizers do not see the unset reads of the
`unset_local` and `moved_phi` twins).

A generator wrote 300 small loop programs over a finite state (two global
`_Bool`s, a byte, a counter, an unset local, the program's own `read()`, dead
`nomsg != nomsg` arms, nondeterministic branches) and found the truth by
exploring the state graph: 235 have an infinite run, 65 end on every run. All
300 at `-m64` and 150 of them at `-m32`: 352 FALSE_TERMINATION, 98 TRUE, no
wrong and no missing verdict.

Programs that look repeated but are not also keep their TRUE: a counter
written through a global pointer, a heap cell, a function-static counter in
the program's own `read()`, and an unset block-scope local re-read on every
turn in a loop that ends whatever it holds.

## Measurement

Every termination task of sv-benchmarks with expected verdict false (1,023),
a random 300 of the 1,588 expected-true ones and the 7 remaining tasks of the
ESBMC comparison: 1,330 runs through `vereda-wrapper.py`, 60 s each, before
(the same tree with only the diagnostic line) and after.

| | before | after |
|---|---:|---:|
| expected false: FALSE_TERMINATION | 895 | 916 |
| expected false: no answer | 128 | 107 |
| expected true: TRUE | 256 | 256 |
| expected true: no answer | 51 | 51 |
| wrong verdicts | 0 | 0 |
| time on the 1,151 answered by both (s) | 622 | 493 |

21 tasks gained, none lost, no other verdict changed. The gains are the 16
refused tasks of the comparison (8 `pals_STARTPALS_*`, 3 `toy*.cil`, 5
`mem_slave_tlm.*`) and `pals_opt-floodmax.3` and `.3.1` (global `_Bool`),
`psyco_net_1` (constant branch), `psyco_security` (phi poison) and
`eca-rers2012/Problem15_label18` (freeze). Each answers in under 9 s and each
is labelled false. No answer disagrees with its label.

## What the audits refuse

The 107 expected-false tasks still unanswered after the change, by the reason
the input audit gives:

| tasks | reason | verdict |
|---:|---|---|
| 51 | admitted, no answer in 60 s | 39 are `seq-mthreaded/pals_*` runs that never leave the ranking stage (below); the rest search without finding a repeat |
| 13 | recursion | rightly refused here: an infinite recursion is no repeated header state |
| 9 | external call (`free`, `fputs`) | needs a model of the heap after `free` (#1766) or of output; refused |
| 8 | local read before it is written | pointer and struct locals of driver `main`s; an arbitrary pointer has no exact meaning for the walk; refused |
| 7 | address of unknown base or unbounded index | #1758 |
| 4 | allocation outside the entry function | #2015 |
| 3 | `ptrtoint` | see below |
| 3 | local of a struct or float type | needs field-wise slots; refused |
| 2 | call with a poison-generating attribute | refused: the promise is not checked |
| 2 + 2 | `udiv`, `urem` by a variable | sound only if the path ends at a zero divisor, as the checked copy does for overflow; not done |
| 3 | address-taken local, indirect call, local accessed in another type | #2246 |

`ptrtoint` (`(unsigned long)ptr > (unsigned long)-4095` in `ldv_is_err`) is
not accepted. The result depends on where the allocator puts an object, and a
cycle the solver finds for one layout need not be a run of the program. Only a
test against zero is the same in every layout.

A call that may call back into the program (#2624) ends the ordinary walk as
soon as the walk reaches it with a guard that does not fold to false
(`walker.cpp`, "which may call a function whose address is taken"), before any
solve, so a repeated state on another path is not looked for there. The run
that avoids such calls is searched on the restricted copy
(`restrictLassoCalls`, two header visits) before that. On
`32_7...mousedev` that copy is refused by its audit, at the `ptrtoint` above
and then at an allocation in a callee, not by the search.

## ESBMC's check

`goto_recurrent_state` saves every symbol the loop, and what it calls,
assigns, and asserts the saved values never come back. It skips a loop with a
write through a pointer, a call through a function pointer, or recursion; it
has no rule on types, names, initialisation or undefined behaviour. Read
against Vereda's audits:

- It is right for the right reason on the 16 tasks of the comparison: the
  cycles go through named scalars only.
- A call to a function without a body is skipped. What that function may
  write through a pointer argument or to a global is not in the saved state
  (ESBMC gives such a call no effect at all), nor is input state such as a
  file position. A loop that reads input until it ends can be called
  infinite. Vereda refuses every such call but the `__VERIFIER_` ones.
- Signed arithmetic wraps in ESBMC's encoding, so a cycle may pass through an
  overflow. Vereda ends the path at an overflow on its checked copy.
- A local declared in the loop and never assigned is not in the saved state
  and is new on every turn, and the pass has no rule for `volatile`. Both
  give more repeats, and are right only under the reading "any value at any
  time".
- An assertion becomes an assumption, which is sound for this property: a
  failing assertion ends the run.

None of these shortcuts was copied.

## The ranking stage on the floodmax tasks

The ranking stage runs before any lasso search or walk. On the eight
expected-true `pals_*floodmax*` tasks of the comparison it does not return:
`pals_floodmax.3.2` was still in `walker::synthesise` after 13 minutes. The
same holds for 39 expected-false `seq-mthreaded` tasks, which print nothing
after loading (`pals_lcr.3.1` was checked by its stack). The loop state has 30
scalars, so a candidate has 60 weights; the transition relation starts from an
arbitrary state and seems to have no linear ranking, which the loop can only
show by collecting counterexamples until the LP is infeasible, one candidate
per counterexample. Nothing bounds that but the number of distinct bit-vector
differences. No general stopping rule was found, so this change leaves the
stage alone.

Follow-up issues: #2671
