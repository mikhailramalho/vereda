# Output calls check that their strings end (#1419)

At main f097650d, `char s[2] = {'a', 'b'}; printf("%s\n", s);` was
SUCCESSFUL, and so were `puts(s)`, `fputs(s, stdout)` and `perror(s)`; ASan
reports a stack-buffer-overflow for the first three (it does not intercept
perror). Two causes. A bodyless printf read no string at all: the walker
handled only its `%n` stores. The models of puts, fputs and perror read the
first byte only, on purpose: a loop to the end would cost an unwinding bound
in every program that calls them.

## The check

`Walk::stringRead` reads the string as `strlenFunction` reads strlen's
argument, with the scan both now share (`stringBytes`): the bytes from the
pointer to the end of its object as terms, stopping at the first known to
be zero. Where none is known to be zero, the read of the byte after the
object is reached exactly when every byte is nonzero, and that read is
checked as any other (`accessChecks`), so the violation is the one strlen
gives: `dereference failure: array bounds violated`, or the heap's, under
the properties that count dereferences. There is no loop, so no unwinding
bound.

It runs for the first argument of the models' puts, fputs and perror, and in
`printed` for each `%s` without a length modifier of a bodyless printf-family
call (printf, fprintf, dprintf) with a constant format. A constant
precision limits the bytes read, and no zero is needed within it (C17
7.21.6.1p8: "If the precision is specified, no more than that many bytes
are written. If the precision is not specified or is greater than the size
of the array, the array shall contain a null character."), so `%.2s` of
`char s[2] = {'a', 'b'}` is defined and `%.5s` of a 3-byte array without a
zero is not.

Not checked, as before: a pointer whose object, offset or size is not a
constant term, or whose validity is not settled (the conditions of
`strlenFunction`); a string with more than 4096 bytes left in its object
(`MaxStringRead`, see the cost below); a precision that is
not a constant; `%s` after a wide conversion that may fail first; and runs
with `--uninit-check`, under which strlen also keeps to its model. A
pointer that is null on one side, as malloc's result is, is checked on its
other side.

sprintf, snprintf and the other calls with bodies read their strings in
`models/printf.c` and were already checked. Bodyless calls outside the
models that take a string (syslog, err, warn, a path given to fopen or
system) remain unchecked.

## Imported tests that changed

`esbmc-unix/github_9354_fputs_fail`, ESBMC's test of this bug, and
`esbmc-cstd/scanf-bug` now give their expected FAILED and are CORE; the
first expects Vereda's property id in place of ESBMC's `strlen.` one.

`esbmc-cstd/scanf` and `esbmc-cstd/scanf_malloc_2` expected SUCCESSFUL and
are now FAILED:

```c
char reg_name[12];
scanf("%11s", reg_name);
printf("The program is now registered to %s.\n", reg_name);
```

scanf may fail at the end of input and leave the buffer unset, and printf
then reads bytes that need not hold a zero. Vereda already reported this
for `strlen(reg_name)` and for a loop over `reg_name` in place of the
printf. Neither ASan nor MSan reports it with empty input, as the stack
happens to hold a zero; with the stack filled with `x` by an earlier call
and no sanitizer, glibc prints the twelve bytes and four more from beyond
the array. Their expectation is now FAILED, with a `// Vereda:` line saying
why.

## Cost

Each byte left in the object is one read term per call. Walk time and
checks of the 124 single-file imported tests that print a string, base
f097650d against the change, on the loaded main machine, so indicative
only: without a size limit `esbmc/github_1336`, which prints strings held
in a 250 KB struct, went from 0.38 s to 12 s of walk; with the 4096-byte
limit it stays at 0.38 s. What remains is about 0.15 s for each printf of a
4096-byte buffer of unknown bytes: `esbmc-nonz3/github_1070` 0.11 s to
0.25 s (one more check), `esbmc-unix/05_pfscan-1.0_01` 0.12 s to 0.26 s (one
more), and `esbmc-unix2/27_exStbFb` 1.35 s to 1.50 s (8 checks to 13). No
other test's walk grew by more than 0.05 s, and no verdict changed but the
four above.
