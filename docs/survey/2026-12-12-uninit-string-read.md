# Strings read by library calls under --ub-uninit-check (#1488)

`char s[1] = {'#'}; puts(s);` gave VERIFICATION FAILED (array bounds
violated) with no flags and VERIFICATION SUCCESSFUL with `--ub-uninit-check`.
ASan reports a stack-buffer-overflow in puts. The same held for printf's
`%s`, for the bodyless calls whose strings the walker reads (regcomp,
fopen, getenv and the rest of `ir::stringOperands`), and for the strings
in execv's argv.

## Cause

`Walk::stringRead` and `Walk::stringArrayRead` returned at once under the
uninitialised-read check. That guard came with the first string read
(#1435), whose survey says those runs keep to the models as strlen does.
The scan reads the string's bytes as terms, and under that check a byte
read has to be checked for initialisation, which the scan did not do.
Rather than read bytes no check covered, it read none, so it lost the end
check as well. printf's `%s` also counted its string as unchecked under
the flag, for the same reason.

## Fix

Both reads now run under the flag, still only where `accessChecked()`
holds, so properties that do not count access checks pay nothing. Each
byte the scan reaches, up to and including the first zero, must be
initialised, as a load of it would be, and execv's argv must hold an
initialised pointer at each slot read, up to and including the null one.
The violation is `read of uninitialised memory`
(`main.uninitialised-variable.N`), the one an ordinary load gives. A byte
that is not initialised ends the scan on that path: the bytes after it
and the end check are reached only where it is initialised, as a load
narrows the path's guard. A precision bounds the bytes checked, so
`printf("%.1s", s)` needs only `s[0]` set. strlen still keeps to its model
under the flag, which checks each byte through its own loads.

## Tests

`tests/vereda/uninit_string_*.c`, each through puts, printf `%s`, a
bodyless regcomp and execv, with `-m32` runs as well:

- unterminated: one byte, no zero. Before: SUCCESSFUL under the flag,
  FAILED without it. After: FAILED (array bounds) both ways.
- uninitialised: `s[1]` not set before the zero at `s[2]`, and an argv
  whose second slot is not set. Before: SUCCESSFUL. After: FAILED (read of
  uninitialised memory).
- terminated: the bytes after the zero not set. SUCCESSFUL before and
  after.
- precision: `%.0s` of an array with nothing set and `%.1s` after one byte
  is set. SUCCESSFUL before and after.

Built natively with clang. ASan with UBSan reports the overflow for puts,
printf and regcomp; it does not intercept execv. MSan reports the
uninitialised byte through puts and regcomp; it reports nothing for
printf `%s` or execv. Valgrind's memcheck reports the printf byte and both
execv cases (`Syscall param execve(argv[0])` and `execve(argv)` point to
uninitialised bytes). No tool reports the unterminated execv string, which
the kernel reads past the array; no native check covers that read. The
terminated and precision tests run clean under all three.

No imported test changes verdict: the change acts only under the flag,
and the 14 imported tests that pass it keep their verdicts.

Follow-up issues: none.
