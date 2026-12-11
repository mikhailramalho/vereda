# String reads after a free

Recorded 2026-12-11.

`stringRead` (#1435) checks that the string puts, fputs, perror and a bodyless
printf's `%s` read ends in its object. It read the string's bytes through
`stringBytes`, which gave nothing unless the object's freed, garbage and expired
states folded to false. A free of a pointer that may be null, as malloc returns,
stores into the dead array at `ite(ok, heap, 0)`, a non-constant index, and the
array read at any other object no longer folds; so after `free(malloc(1))`, an
unterminated stack string was not checked and the program was SUCCESSFUL while
ASan reports a stack-buffer-overflow (#1466). A printf `%s` of a freed string
was not checked at all, as nothing else reads its first byte.

Two fixes were open: settle the dead array in `Memory::free` (store per arm of
a choice of objects, or skip the null arm), or check the string whatever the
state is. The second was taken. A string read fails at its first byte when its
object is dead, and the models of puts, fputs and perror already read that
byte; for printf, which has no model, `stringRead` now makes that byte's
freed, garbage, expired and bounds checks (`readChecks`, the part of
`storeChecks` without the null and write checks). The end-of-object check is
then guarded by the object being live, so it holds for any dead state, folded
or not, and of any shape (a choice of two heap objects freed, a conditional
free). Settling the dead array would only have covered the shapes it splits,
and changes the encoding of every free.

printf's `%s` of a null pointer is still not checked: glibc prints `(null)`,
and ASan and UBSan do not report it, while C17 7.21.6.1p8 leaves it undefined.

`strlenFunction` keeps the liveness gate: without it, it falls back to the C
model, whose loop checks each read, so nothing is skipped there, only slower.
That fallback, and `conversionLength`'s printf count, still lose their fast
path after a free of a pointer that may be null; settling the dead array in
`Memory::free` would get them back.
