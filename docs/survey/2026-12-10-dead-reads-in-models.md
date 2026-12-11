# Dead reads in the C library models

Fixes #1385, a follow-up of #1137. The models (`models/*.c`) are not
prepared by `src/ir`: CMake compiles each with clang and runs `opt` with
`mem2reg,sroa,instcombine,scalarizer,loop-simplify,lcssa`, and `linkModels`
adds only the null checks (`checkDereferences`) after linking. So the rule
of #1137, a `__vereda_check_access` before each load until the passes are
done, cannot reach them: InstCombine has already deleted a model's dead
load when the bitcode is built.

## What the models hold

For each model and both widths: after `mem2reg,sroa`, every load not
volatile in the source was made volatile, so that InstCombine folds the
users but keeps the loads, then made plain again, and `adce` run. A load
`adce` then deletes is one whose value is dead.

Two reads, both in `printf.c`'s `format`, and no other in any model:
`(void)va_arg(ap, double)` and `(void)va_arg(ap, long double)`, the argument
a `%f`, `%e`, `%g` or `%a` conversion consumes and whose value the model
does not print. The other loads InstCombine removes from the models (in
`memccpy`, `atoi_helper`, `strto`, `getdelim`, `timegm`, `getaddrinfo`,
`vasprintf`, `rem_pio2`) take their value from a store or load of the same
pointer just before, which keeps its check. The reads `puts`, `fputs`,
`perror`, `write` and `__vereda_ioctl` make only for their check are
volatile already.

## Effect

`sprintf(b, "x%fy")` with no argument, undefined by C17 7.21.6.1p2, gave
VERIFICATION SUCCESSFUL under `-m32`, where `sprintf(b, "x%dy")` fails with
array bounds violated: the variadic arguments are an object of the size the
caller passed. With `%Lf` neither width reported the missing argument
(under `--unwind 400` only an unwinding assertion in `format`). On x86-64 a missing
`double` or `int` is read from the register save area, which always has
its full size, so neither is reported, before or after; that is a limit of
how the area is modelled, not of this change.

ASan and UBSan do not report a missing variadic argument (run on the
64-bit programs; there is no i386 runtime here); clang warns
`-Wformat-insufficient-args`.

## Change

The two reads go into a volatile local, as the models' other reads made
for their check are volatile. `printf-32.bc` grows from 28,600 to 28,700
bytes and `printf-64.bc` from 29,320 to 29,436; `format` gains two loads
and two volatile stores per width. Walk time is not measured.

## Not adopted

Building the models through `src/ir` so that the rule of #1137 applies to
them: a new build step for two reads. A build-time test that runs the scan
above would keep a new dead read from going unnoticed; it is not added
here.
