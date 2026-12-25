# The strings of fputs_unlocked, wide formats and dynamic precisions (#976, #833)

Since #1419 the walker checks that the strings of `puts`, `fputs`, `perror`
and a `%s` of `printf` end inside their object. Still SUCCESSFUL on an array
with no end were `fputs_unlocked`, `fputws`, `printf("%ls")`,
`printf("%.*s")` with a precision that is not constant, a `%s` after a `%ls`,
and every string of `wprintf`, `fwprintf` and `swprintf`.

LLVM's `getConstantStringInfo` also read a wide format as bytes, so
`L"%d"` was the string `"%"`. The walker then took the call to store nothing
through its arguments: `wscanf(L"%d", &x)` and `wprintf(L"%n", &x)` left `x`
unchanged. Both calls are now opaque ones, which may store anything there.

## The check

All of them go through `Walk::stringRead`, which now takes the precision as a
term, the width of a character, and whether the call converts the characters.
A constant wide format is turned into a narrow one of the same length and read
by the same scanner, `printed`.

A `%ls` of a narrow call and a `%s` of a wide one are converted. A character
the locale does not know ends the call, and several bytes may count as one
character in the precision of a wide call. So a bad read is reported only where every
character before it is ASCII, which reads the same in each locale. Where only
another character leads to it, the run ends UNKNOWN. `swprintf` ends when its
buffer is full, so a bad read there is reported only while the conversions
before it are known to fit.

Not covered: the text a wide call writes, its result, the `_chk` names, and
wide formats that are not constant. A wide call on a stream already used for
bytes is undefined (C17 7.21.2p4); glibc returns without reading the string,
and Vereda reports the read.

## Native answers

AddressSanitizer does not check `fputs_unlocked`, `fputws`, any wide
printf, or a `%ls` of printf. 39 such calls and controls were therefore run
with the string placed against an unreadable page, in the C and C.UTF-8
locales. Each call Vereda reports read past the end in both, except for the
stream case above.

## Cost

A string with a known end adds no check. On 25 busybox, coreutils and
termination tasks that print strings (valid-memsafety, `--unwind 2`), the size
of the SMT dump is the same for each, and instructions differ by under 0.2%.

Follow-up issues: none
