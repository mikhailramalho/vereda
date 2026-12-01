# Use-after-free checks

The second slice of valid dereference (#29), on top of the null check
(`2026-11-30-null-dereference-checks.md`): an access through a pointer
into a heap object the path already freed fails, as ESBMC's
`dereference failure: invalidated dynamic object`
(`<function>.invalidated-dynamic-object.<n>`). It shares the null check's
call and switch: on under property `all` with `--ub-pointer-check`, off
under `--property-file`.

## Design

The null check's call, `__vereda_check_deref`, now carries the claim. The
walker asks `Memory::freed(st, p)`, which tells where `p` points into a
heap object the path freed: for each heap object among `p`'s candidates,
`object(p) == o` and `dead[o]`, with `dead` the path-local liveness array
valid free (#30) keeps in `memory::State`. A read of `dead` at a constant
object id folds to false for an object never freed, so the claim vanishes
as the walk builds it wherever no free could reach the object; invalidFree
now takes its `dead` reason from the same function. Object 0 and objects
made from integers are never heap objects, so `free(NULL)` and a null
pointer make no claim; realloc's model frees the old object after a move,
so the old pointer is dead from then on, and where the new allocation
fails the old object stays live.

The null check dropped a call whose base LLVM knew not null
(`isKnownNonZero` with a dominator tree: after an earlier access through
it, or a `p != NULL` test). That is wrong for liveness, since `p` can be
accessed, freed and accessed again. `settleDerefChecks` now drops only a
call whose base is into allocas or globals, also through a choice of them
(`p = c ? &h : &g`, by `getUnderlyingObjects`), which are never freed (stack
lifetime, ESBMC's "accessed expired variable pointer", is a later slice).
Keeping a call for a choice of globals in an endless loop that only stores
made #373's rule (such a loop checks nothing) no longer apply, so those go
too.
The call gets a second argument, an `i1` saying whether the base may be
null, false where it used to be dropped, so the walker makes the null
claim only where it did before and `p->a + p->b + p->c` still reports a
null `p` once.

The claim is reported where the access is; inside a library model, at the
program's call, as the null check is (ESBMC names the model's frame).

## Cost

The calls the null check dropped for pointers known not null now stay, so
default-mode runs walk more of them; most fold, as `dead` read at an object
never freed is false. `tests/bench.py` on 60 heap and pointer regression
tests (cbmc Malloc/Free/Pointer, ESBMC memory and list tests, Vereda's
`mem_*`), main 40ce9b8f against this branch side by side: no test changed
walk, solve or wall time or peak memory beyond noise; the one difference is
`01_cbmc_Free1`'s verdict. These are small programs; the nightly BenchExec
run covers property-file runs, which carry no check.

## Results

Thirteen tests (`tests/vereda/deref_freed_*`), each verdict and line checked
natively with gcc -O0 and AddressSanitizer: read and write after free,
through an alias, a struct field, a list node freed before its `next` is
read, a conditional free, a new allocation after the free, realloc moving
the block, strlen of a freed string (reported at the program's call), a
null pointer still reported once, `--multi-property`, and
`--ub-pointer-check=false`. Two of them forbid a failure, not a check, at
lines where the freeing path cannot reach: the check is made there and
passes, since `dead` after the paths join reads as the free's condition.

Across the imported suite four tests change, all from SUCCESSFUL to their
expected FAILED, and are promoted to CORE: `esbmc/github_8006`, `_alias`
and `_realloc` (read after free, through an alias, through realloc's old
pointer) and `cbmc/01_cbmc_Free1` (conditional free). None got worse. Most
of the other imported tests expecting a use after free are out of scope:
use after return or scope ("accessed expired variable"), invalid pointers
from integers (#629).

## Left

- Stack lifetime: a pointer to a local used after its function returns or
  its scope ends (#635).
- Freed memory read by operations the walker handles natively: the
  `printf` family's format and `%s` arguments (`esbmc/github_10303_fail`),
  and `memcpy`, `memset`, `memcmp` (#630).
- ESBMC names the frame of a check inside a library model
  (`strlen.invalidated-dynamic-object.1`); Vereda reports it at the
  program's call to the model (#636).

Follow-up issues: #635 (stack lifetime), #630 (native memory operations and
the printf family), #636 (property ids of checks in models).
