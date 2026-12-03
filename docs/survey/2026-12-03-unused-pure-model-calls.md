# Unused calls to modelled pure functions (#702)

glibc declares atoi, strlen, strcmp and others pure or const, and clang turns
that into `willreturn memory(read)` (or `memory(none)`) on the program's
declaration and on each call. InstCombine deleted such a call when its result
was unused, before linkModels linked the model, so `atoi(maybe_null)` alone
gave TRUE. `keepModelledCalls` now strips `willreturn` and `memory` (and a
`noalias` result) from the declarations of the functions the models define,
and from their calls, before InstCombine; inferattrs, which runs after it,
still gives bodyless declarations their attributes.

The library simplifications Vereda relies on are unchanged: on a program
with `printf("%s\n", s)`, `stpcpy(d, "ab")`, `strlen("abc")` and `atoi("0")`,
main's IR is the same before and after (puts, a memcpy of 3 bytes, both
calls folded).

Vereda's suite (1,502) passes; of the 6,537 imported ESBMC tests, two FUTURE
tests now give ESBMC's verdict and are promoted to CORE: `esbmc/getenv4`
(strlen of getenv's maybe-null result) and `esbmc-unix/github_1009_fail3`
(atoi(NULL)). New tests: `lib_unused_pure_call.c`, `lib_unused_pure_strlen.c`
(FALSE_DEREF, TRUE on main) and `lib_unused_pure_call_ok.c` (TRUE).

The local model wrote `keepModelledCalls` from a tests-first brief, in one
round; review dropped its removal of parameter attributes, which the issue
did not ask for.
