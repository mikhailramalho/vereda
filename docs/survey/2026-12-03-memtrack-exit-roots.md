# valid-memtrack at exit: which frame values are roots (#764)

At a call that ends the program (`exit`), `untracked` takes the pointers the
active frames hold in registers as roots. It took every value bound in
those frames, temporaries the frame no longer uses included, so in
`memsafety/global-atexit-2` (expected `false(valid-memtrack)`) the pointer
`f` stored into `*g` kept the object tracked after the atexit handler freed
`g`, and the answer was TRUE.

ESBMC roots only source-level locals. Reading them from debug records
alone would lose a root whenever an optimisation drops a record, and give a
false alarm. A value is now a root if a debug record names it (a source
variable) or if the frame uses it after where it stopped: at the exit call
for the innermost frame, at its calls to the next frame for the others. A
use counts in a block reachable from there, later in the same block, or in
a phi on an edge leaving it. A frame whose call to the next one cannot be
found keeps every value, as before.

The 345 valid-memsafety tasks of the #764 sample (all of `ldv-memsafety`,
250 others at random, 60 s): `global-atexit-2` became right, nothing else
changed. The Vereda suite and the 161 imported memory-safety tests pass.
