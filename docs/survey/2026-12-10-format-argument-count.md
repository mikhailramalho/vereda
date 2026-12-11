# Counting the arguments of bodyless printf and scanf calls

Fixes #1398, a follow-up of #1395. After #1397 a variadic argument the call
did not pass is an array bounds violation wherever the callee's body reads
it. `printf`, `fprintf`, `dprintf`, `scanf`, `fscanf` and `sscanf` have no
body and no model: the walker handles the call (`Walk::printed`,
`Walk::scan`) and stopped at the last argument passed, so `printf("%d\n")`
verified at both widths. With too few arguments for the format the
behaviour is undefined (C17 7.21.6.1p2, 7.21.6.2p2).

## Rule

Where the format is a constant without positional `$` arguments, which is
where the walker already parses it, `formatArguments` counts what it
consumes: one per conversion; in printf one more for each `*` width or
precision and none for `%%` or glibc's `%m`; in scanf none for `%%` or a
conversion a `*` suppresses. A call passing fewer fails with the array
bounds property, as the read past the arguments does in a function with a
body, worded "array bounds violated by a format with too few arguments".
More arguments than the format reads are fine.

A format with a conversion outside the standard's and glibc's letters, or
cut short, gives no count and the call is handled as before; so does a
positional or non-constant format. The check is made only for those six
functions, under glibc's `__isoc99_` and `__isoc23_` names too: a bodyless
function of another library whose name ends in printf may read its format
another way.

`sscanf` has no model, so #1397 does not cover it; it is covered here.
`sprintf`, `snprintf` and `asprintf` have a model and are #1397's.

ASan and UBSan do not report a missing variadic argument; clang warns
`-Wformat-insufficient-args`.

## Cost

One pass over a constant format per such call, and a claim only when
arguments are missing.
