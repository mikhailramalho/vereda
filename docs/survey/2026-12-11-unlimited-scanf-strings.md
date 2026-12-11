# scanf strings of no width (issue #1210)

Recorded 2026-12-11.

`esbmc/github_1513` timed out under `--multi-property` on every CI run. The
program reads a count, declares a VLA of that many structs, and in a loop
reads `scanf("%s", players[i].name)` into a 30-byte member and `strcpy`s a
constant into another. Incremental BMC raised the bound by one each time,
every bound being too small for `strcpy`'s loop, and reported nothing.

## What held the verdict back

Not `--multi-property`. `solver::decide` reports each assertion it finds
violated through its callback at once, and the driver prints the trace and
stops with FAILED whenever an assertion fails at a bound; unwinding checks
only ask for a larger bound when no assertion failed. The bound grew because
no assertion could fail.

The scanf model wrote a `%s` of no width through the end of its object and
checked only a one-byte store, so the string could never overflow, though
input can be any length. ESBMC reports it as `buffer overflow on scanf` at
bound 1 (with its `--no-unlimited-scanf-check` to turn it off). A native
build under clang ASan+UBSan given a 200-character name reports a
dynamic-stack-buffer-overflow WRITE in scanf.

The VLA's count is also reachable at zero or below at bound 1, which ESBMC
reports as `VLA array dimension must be greater than zero` and UBSan as
`variable length array bound evaluates to non-positive value`. Vereda does
not check it: clang zero-extends the count before the alloca, and
`--vla-size-check` covers only sizes above PTRDIFF_MAX. That needs a check
of its own (clang's `vla-bound`, whose trap code `ir/sanitizer.h` already
names), so it is left out here.

## The change

A `%s`, `%[` or `%ls` of no width read by scanf or fscanf (and their wide
forms) now takes a fresh length, and its count plus the terminator is checked
against the rest of the object as a bounded string's is, under the same
comment `dereference failure: array bounds violated by scanf length`. Some
input overflows any object, so the check fails wherever the conversion is
reached and assigned. The write stays the havoc through the end of the
object, so a path going on past the report under `--multi-property` sees
the same memory as before.

sscanf and swscanf are left out: their source string bounds the length, and
a fresh one would report sources that fit. Bounding it by the source's
length needs its string length, which the model does not compute.

`--unlimited-scanf-check=false` turns the check off, and the importer
translates ESBMC's `--no-unlimited-scanf-check` to it.

github_1513 now gives FAILED at bound 1 in about 3 s.

## Tests

Of the 295 imported tests run with `--multi-property`, only github_1513 and
github_1293 change verdict, both to the FAILED they expect. Of the other
tests calling the scanf family, scanf-false and the three
`scanf_*_overflow_bug` tests now give ESBMC's FAILED, and scanf-true-2 and
scanf_malloc_false, which need ESBMC's off switch, give their verdicts with
it. All eight become CORE. No test gives a worse verdict.

Follow-up issues: #1496 (a non-positive VLA size is not checked). An overflowing sscanf %s needs the source's string length in the model; not filed until a task needs it.
