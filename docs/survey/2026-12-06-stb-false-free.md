# stb's false invalid free (#962)

`memsafety-cve/stb.yml` (ILP32, expected valid-deref) reported
`start_decoder.invalid-pointer-freed` at line 544 since 25febe36 (#842), where
ebbd4b6d found the expected heap out-of-bounds write at line 528 at bound 13.
The counterexample frees `comment_list[0]`, which on its inputs (an 8-byte
stream starting with 1) is a valid `malloc(8)` result, so the report was false.
A bisect of ebbd4b6d..25febe36 in the CI mode (`--incremental-bmc`) found #842.

The trigger was #842's fold of a dereference's null check through the path's
facts. Each folded check was implied by its guard (a solver query at the walk
confirmed all 105 of them), so the fold itself was sound, but dropping the
`not null` conjunct changed what memory could see. `Memory::side` picks one
side of an `ite(c, p, q)` pointer only by structural entailment from the
guard, not from the facts. `comment_list` is `ite(length > 0, array, null)`,
and the loop knows `length > 0` only through its facts, so the store
`comment_list[i] = ...` also wrote object 0 under a condition that cannot
hold. Object 0 is both null and the memory outside the program, and
`Memory::pointers` turns that store into an unconditional edge: outside memory
then holds pointers to every exposed object, heap objects always being
exposed. Each bodyless `printf` writes outside memory, so with reach it
havocked every heap object, `comment_list` included, and the free read a
garbage pointer (object 0, offset 0x0E0EAC01 in the model). Without the fold
the same `printf` calls reached no object.

Letting `Memory::side` also consult the facts gives stb its expected answer,
but changes `deref_garbage_sign` and `deref_null_argv` to false array-bounds
failures although every pick it made there was implied by the guard, so a
further shape-dependent step sits in that path; not pursued here. The change
kept is to restore the null check as before #842, which keeps the conjunct in
the guard. The own suite passes (2,254 tests). `rd.c`, the reduced program now
`tests/vereda/free_after_bodyless_call_maybe_null_store.c`, runs at
`-m32 --unwind 9` in about 1 s with the fix and fails after 36 s without it.

At bound 13 stb's solve is slow from scratch with or without the fix (about
290 s and 4.6 GB for `--unwind 13`), as it is on main, so under CI's 60 s the
task now ends without a verdict instead of with a wrong one.

The imprecision underneath, a store under an impossible condition giving
havocCall's reach an edge from outside memory, remains; fixing it would let
the #842 fold return.
