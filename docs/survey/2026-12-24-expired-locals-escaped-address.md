# A local accessed after its block ended, through an address that left

Issue #2633: four programs that access a local after its block has ended gave
`VERIFICATION SUCCESSFUL`, at 32 and 64 bits.

```c
int *keep; int main(void){ {int l=1; keep=&l; *keep=2;} return *keep; }       // 1
int *keep; int main(void){ {int l=1; keep=&l; *keep=2;} *keep=3; return 0; }  // 2
int main(void){ volatile int n=2; int *q=0; {int l[n]; l[0]=1; q=l;} return *q; }   // 3
int main(void){ volatile int c=1; int *q=0; {int l; q=&l;} c=c+1; return *q; }      // 4, with --overflow-check
```

## Causes

The walker ends a local's life at `llvm.lifetime.end` only for the locals
`ir` marks (`keepExpiredLocals`) or whose address still leaves them in the
final IR. Five things lost the check.

- 1 and 2. `keepExpiredLocals` looked for an access after the end through the
  local itself, a GEP, a phi or a select. A pointer read back from memory is
  none of these, so the local was not marked. InstCombine then forwarded the
  stored address to the later access, `keep`, written only in `main`, became a
  local, and the mem2reg that follows promoted both. Nothing was left to
  check.
- That same late mem2reg also promotes a marked local once only loads and
  stores of it remain.
- 4. With an overflow check, a second InstCombine settles the checks. It
  erases a `lifetime.start` and `lifetime.end` with nothing between them, and
  the local never dies.
- 3. A variable-length array has no lifetime markers. Clang saves the stack
  pointer before it and restores it where the block ends; the walker took
  `llvm.stackrestore` to change nothing.
- Found by the random programs below: a read after the end whose value nothing
  uses (`s += *p; return s - s;`) was erased by InstCombine with no check left
  behind, because LLVM takes a local to be dereferenceable wherever it is
  read.

## Fix

- `keepExpiredLocals` marks a local whose address goes into memory, to a call
  that may keep it, or anywhere else the search does not follow (a cast, a
  return, an aggregate), unless each of its ends is followed only by other
  markers and the function's return. In that case nothing runs between an end
  and the return, where the walker already ends the locals of the call. The
  rule does not ask where the address goes or who reads it back.
- The marked locals are held in memory, with their markers, across the late
  mem2reg runs and the InstCombine that settles overflow checks, the same way
  they were already held across SROA and the first InstCombine.
- A load from a marked local always gets its access check.
- The walker records, at each `llvm.stacksave`, how many variable-length
  arrays and allocas the call has made, and `llvm.stackrestore` of that value
  ends the life of the later ones (C17 6.2.4p7). A restore of a value that is
  no single save of the call gives `VERIFICATION UNKNOWN`; no test or task
  below reached that.
  Pointer queries (#2639) already marked escaping locals and took every such
  array as possibly ended, for programs that call one; that stays, and the
  rule here covers every program.

The exception for ends followed by the return matters for cost. Without it,
24 of the 28 locals of `esbmc/32_floppy` were marked (CIL declares every local
at function scope) and its peak memory under the pointer checks rose from
1257 MB to 1452 MB. With it none is marked, as before.

## Why valid programs stay valid

Every entry of a block starts the local as a new live object (C17 6.2.4p6),
which the walker already did for marked locals; a goto back into a block and a
loop body are the same case. A restore ends only the arrays made after its own
save, so the outer array of two nested ones stays alive. Memory from `alloca`
in a block without a variable-length array has no restore and lives until the
return. An array made on another path was never allocated on the path that
restores, so ending it there changes nothing.

## Measurements

| | Before | After |
| --- | --- | --- |
| Programs 1 to 4, 32 and 64 bits | SUCCESSFUL | FAILED |
| 900 random programs: wrong SUCCESSFUL | 53 | 0 |
| 900 random programs: wrong FAILED | 0 | 0 |
| 60 sv-benchmarks tasks, verdicts | 17 true, 15 false, 28 timeouts | the same on every task |
| The 32 tasks both finish, total time | 78.9 s | 71.1 s |
| `esbmc/32_floppy`, pointer checks on | FAILED, 102 to 125 s, 1251 to 1267 MB | FAILED, 77 to 120 s, 1254 to 1267 MB |
| `esbmc/32_floppy`, its own flags | FAILED, 42 to 68 s, 1245 MB | FAILED, 58 to 69 s, 1237 to 1244 MB |
| `esbmc-unix2/27_exStbFb` | FAILED, 1.9 to 2.5 s, 132 MB | FAILED, 2.0 to 2.9 s, 132 MB |

The random programs have nested blocks, two-iteration loops, variable-length
arrays, and pointers kept in globals, on the heap, in struct fields, in other
locals and through two callees. Each is deterministic, and an interpreter over
the generator's own tree gives the truth: a block entry makes new objects and
its end kills them. 600 ran with the default checks and 300 with
`--overflow-check`. AddressSanitizer agreed on every program it can judge: it
reported 107 of the 157 invalid ones and none of the valid ones. It is silent
when a later entry of the block makes the stale address valid again, and for
variable-length arrays; those follow from C17 6.2.4p6 and p7.

The 60 tasks are 30 unreach-call and 30 valid-memsafety tasks, for each
property one from each of 30 folders chosen at random, 60 s each with
incremental BMC and k-induction. The time difference is noise: no task changed
by more than the spread between runs. The two tracker programs were measured
three times each on a busy machine, hence the ranges; the IR handed to the
walker for `32_floppy` is the same before and after, and `27_exStbFb` gains four
marked locals.

The 28 new regression tests are safe and failing twins for each way the
address leaves, for loops, goto, the empty block under `--overflow-check`, the
unused read, and variable-length arrays alone, in a loop and nested, plus two
safe programs: `alloca` in a loop body and a `longjmp` out of a block. All of
them give the expected verdict under each check flag, `--multi-property`,
`--k-induction` and `--incremental-bmc`, at both widths.

## Not covered

A `longjmp` out of a block does not end the block's locals: the jump skips
the markers. `setjmp` then reads the local through a kept pointer and the
result is SUCCESSFUL. This was so before the change.

Follow-up issues: #2670

## Addresses passed to a callee

The search for locals to keep runs before LLVM has inferred which arguments
a body keeps, so at first every local passed to a helper counted as escaped,
and induction, which does not support a followed life, lost loops such as
`int l; get(&l);`. The search now follows the pointer into a defined callee
and through its own calls. A local whose address is stored in memory
(`g = &l`) is still followed, and a loop around it has no inductive step.
