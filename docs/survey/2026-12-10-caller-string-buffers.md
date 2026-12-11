# Caller string buffer contracts (#1445)

The front end does not define `_GNU_SOURCE`. Compiling a `<string.h>` probe
with its default Clang flags produces an `i32 @__xpg_strerror_r` call, so the
new model implements the XSI `int` interface via glibc's header redirection.
The GNU pointer-returning interface, declared under `_GNU_SOURCE`, keeps the
name `strerror_r` and is modelled beside it (see the review paragraph below).

`models/buffer.c` implements the seven requested output contracts. Success
chooses a nondeterministic terminator offset strictly below the supplied size,
writes nondeterministic bytes before it, and stores zero at that offset.
These are contract abstractions, not implementations of formatting, address
conversion, error-message text, or the host's names and configuration.
No new walker mechanism is involved. Writes stop at the terminator, preserving
surrounding caller bytes. Unspecified errno values are nondeterministic.

`inet_ntop` reads the appropriate address object, returns the destination on
success, and returns null with EAFNOSUPPORT or ENOSPC on failure. It leaves the
output unchanged on failure, matching glibc. `strftime` checks the format and
time pointers, returns a length below the bound on success, and returns zero
on failure, with the first n - 1 bytes unconstrained. A zero result does not
promise termination, including when the size is zero. The XSI `strerror_r`
returns zero on success and EINVAL or ERANGE on failure. `ttyname_r` and
`getlogin_r` return zero or a positive error number.

`gethostname` returns zero or minus one. POSIX permits truncation without a
terminator when the bound is insufficient; this model targets glibc, which
reports that situation as ENAMETOOLONG rather than successful truncation.
`confstr` returns the full required size including its zero, and even truncated
output terminates when a nonnull buffer and positive size are supplied. Its
zero-size/null-buffer queries do not write. A zero return allows either no
configuration value (errno unchanged) or an invalid name (EINVAL).

Fourteen new tests print each successful result and, in separate `_false`
files, write one byte beyond the size passed. They use the memory-safety
property. The initial reachability-property headers incorrectly disabled
bounds checks; the final headers correct this, and focused ctest validation
checks all fourteen. Native Clang ASan/UBSan runs agree: seven clean exits,
seven stack-buffer-overflow failures. LeakSanitizer was disabled because the
container prohibits the ptrace operation it needs. The environment need not
provide a terminal or login name, so native success branches for those calls
are conditional, whereas symbolic tests explore success.

The only imported tests with actual calls (rather than declarations) are
`time_h_strftime_bounded`, `time_h_strftime_null_fmt_fail`, and
`time_h_strftime_zero_on_fail`. The first and third now pass and are promoted
from FUTURE. The null-format test continues to fail as expected. Single paired walk measurements (sum across incremental bounds) were 0.001
versus 0.009 seconds for the bounded test, 0.001 versus 0.001 for the null-format
test, and 0.001 versus 0.002 for the one-byte failure test. These are millisecond
measurements, not statistically robust performance conclusions.

The change adds 200 source lines and removes six obsolete test metadata lines.
The requested configure initially failed because the shared dependency cache
has no Rust compiler and downloads are unavailable. The existing local Rust
1.100.0 compiler uses LLVM 23.1.5; setting RUSTC_EXECUTABLE to that compiler
allows the otherwise requested configuration and build to succeed.

Final ctest validation: each requested split reported `100% tests passed,
0 tests failed out of 2060` (98.37 and 102.13 seconds), with two and three
skips respectively. The focused run reported `100% tests passed, 0 tests
failed out of 17` (9.94 seconds). `git diff --check` passed.

Follow-up issues: exact text and format semantics beyond these buffer contracts.

In review the `inet_ntop` model was narrowed to its real contract: the text
is 7 to 15 bytes for IPv4 and 2 to 45 for IPv6, under INET_ADDRSTRLEN and
INET6_ADDRSTRLEN, and the call fails with ENOSPC exactly when the text and its
zero do not fit. With a text of any length below the given size, copying an
IPv4 address from a 64-byte buffer into an INET_ADDRSTRLEN one was reported
as an overflow it cannot be (`buffer_inet_ntop_fits.c`).

A second review compared every failure path with glibc 2.42's source and
found the models wrote more than glibc does. glibc's XSI strerror_r
(`__xpg_strerror_r`) copies a truncated, terminated text whenever the size is
positive, on ERANGE (then exactly n - 1 bytes) and on EINVAL (the snprintf'd
"Unknown error N"), so a caller may print the buffer after either; the model
left it unterminated. No failure path of `getlogin_r` writes the buffer.
`ttyname_r` returns EINVAL for a null buffer and ERANGE for a size below
sizeof "/dev/pts/" before anything else, so it can never succeed with fewer
than ten bytes; a bad descriptor or one that is not a terminal fails before
writing, and only failures after readlink and the /dev scan leave bytes
behind, always terminated within the size. `gethostname` copies utsname's
`nodename`, a char[65], so the name is at most 64 bytes and a size of 65 or
more always succeeds; it now picks the name's length first and fails with
ENAMETOOLONG exactly when the name and its zero do not fit, as `inet_ntop`
does. `strftime` stores a piece only while it and the final zero fit, so a
failure never writes s[n - 1]. The GNU strerror_r, which main did not model
either, returned an unconstrained pointer and wrote nothing, so a NULL
dereference glibc cannot cause was reported and a write of "Unknown error
99999" past a four-byte buffer given as 64 was missed; it now returns either
`strerror`'s static text, writing nothing, or the buffer, filled with a
terminated text when the size is positive. `confstr` and `inet_ntop` already
wrote only what glibc writes. Each case has a test (`buffer_strerror_r_erange`,
`buffer_getlogin_r_keep`, `buffer_ttyname_r_keep`, `buffer_ttyname_r_small`,
`buffer_gethostname_fits`, `buffer_gnu_strerror_r`, `buffer_strftime_last`,
most with a `_false` twin); eight of them failed with the earlier models.
Native ASan/UBSan runs agree with every verdict except
`buffer_gethostname_fits_false`, which needs a 64-byte host name the test
machine does not have; a pseudo-terminal run confirmed ttyname_r's ERANGE
with a nine-byte buffer.
