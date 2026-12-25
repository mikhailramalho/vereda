# Classify address casts and library calls in one place

An audit named three questions that several stages answer with their own list:
which casts read a pointer's address, which calls allocate, check or report a
sanitizer failure, and which calls report an error or end the process. This
note records what each difference was worth.

## Address casts: a wrong SUCCESSFUL

`ptrtoaddr` gives the number `ptrtoint` gives and does not expose the
pointer's provenance. The encoder took both. The analysis that decides whether
a program can see where an object lies matched `ptrtoint` alone, and so did
the pass that keeps InstCombine from turning a comparison of addresses into
one of objects.

| IR program, both widths | Truth | Before | After |
| --- | --- | --- | --- |
| address of `x` above that of `y`, two locals | can fail | SUCCESSFUL | FAILED |
| two live objects overlap | cannot fail | SUCCESSFUL | SUCCESSFUL |
| `malloc` after a `free` returns the same address | can fail | SUCCESSFUL | FAILED |
| two live blocks share an address | cannot fail | SUCCESSFUL | SUCCESSFUL |

clang 23 writes `ptrtoint` for a C cast or a pointer difference at every
level, and rustc writes it for `addr()`. `ptrtoaddr` comes from the loop
vectorizer's overlap test at -O2 and from InstCombine's rewrite of
`sprintf(b, "%s", p)`, a difference within one object. So C compiled by the
front end did not give a wrong verdict; optimized or handwritten IR could.

The 435 single-file C tests whose IR has a `ptrtoint` were run twice, as they
are and with each address-wide `ptrtoint` written as `ptrtoaddr`. Before, 13
verdicts differed between the two, seven of them SUCCESSFUL for a program that
fails. After, three differ. In two, `github_6804_resolved` and
`expired_return_byval_address_fail`, the program goes back to a pointer
through `inttoptr`, and LLVM may assume that pointer reaches no object whose
provenance nothing exposed: the rewritten program is not the C one. The third,
`mem_roundtrip_table_safe`, runs out of time, as InstCombine does not cancel
that round trip. No verdict on the tests as they are changed.

`ir::addressOperand` answers for both casts. Questions about provenance stay
with LLVM's capture information, and the static race proof still takes a
`ptrtoaddr` of any pointer: it exposes nothing, and each `inttoptr` is checked
on its own. The Andersen graph and the inline assembly lowering still match
`ptrtoint` alone. The second refuses the other cast. The first misses the
escape, which matters only to a pointer rebuilt from the address, and LLVM
gives such a pointer no provenance.

## Allocators, checks and sanitizer reports: missed proofs

The audit read the short allocator lists as gaps. Most are not. `realloc`,
`aligned_alloc`, `valloc`, `strdup` and `strndup` have models that call
`malloc` and `free`, and an analysis that enters bodies needs only those two
names and `calloc`. The points-to graph names the public call instead, so the
analyses that ask it need the long list.

| Function | Argument | New block | `returnsFreshBlock` | `allocator` in writes.cpp |
| --- | --- | --- | --- | --- |
| `malloc` | size | indeterminate | yes | yes |
| `calloc` | two sizes | zero | yes | yes |
| `aligned_alloc`, `valloc` | size, alignment | indeterminate | yes | yes |
| `strdup`, `strndup` | read | a copy | no | yes |
| `realloc` | read and freed | a copy | no | yes |

A list that misses a name refuses the proof at every place examined, so none
gave a wrong verdict. Two cost one:

- The threaded walk knew the sanitizer handlers for division and null
  arguments only. A program with a thread and a conversion from float was
  UNKNOWN under `--ub-float-cast-overflow-check`.
- The termination proof asks whether a bodyless call may run a function whose
  address is taken. It did not know the check in the model of `realloc`, or
  `memcpy`, so `realloc` in a program that takes a function's address gave
  UNKNOWN.

## Error calls and process ends: missed proofs

The walker ends the path at `abort`, `exit`, `_Exit`, `_exit` and
`quick_exit`, and at a failed assert under each of its names. Most analyses
had only `abort`, `exit` and at times `_Exit`, and several knew `__assert_fail`
alone.
`ir::endsProcess` and `ir::reportsError` name the walker's sets. A termination
proof no longer refuses `_exit` or `quick_exit` where a function's address is
taken. `at_quick_exit` stays refused, so a handler that loops is not missed.

The ends differ where something runs before them. Handlers from `atexit` run
before `exit` only, and ir puts their call there. The leak checks single out
`abort`. Those places keep their own tests.

## Control

276 tasks main solves in the last nightly run, drawn over all categories with
more from the concurrency and heap ones, were run twice on each build with
the nightly flags and 60 s. No two verdicts differ. Three tasks near the time
limit ran out of time in some rounds. Side by side they do no worse than
before, and the few tasks slower in one round take equal times. The nightly run has
no task whose answer the missed proofs above cost.

An error in a handler `at_quick_exit` registers is missed, before this change
and after it, because `quick_exit` ends the path without running the handler.

Follow-up issues: #2675
