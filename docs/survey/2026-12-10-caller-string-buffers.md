# Caller string buffer contracts (#1445)

The front end does not define `_GNU_SOURCE`. Compiling a `<string.h>` probe
with its default Clang flags produces an `i32 @__xpg_strerror_r` call, so the
new model implements the XSI `int` interface via glibc's header redirection.
The GNU pointer-returning interface is deliberately outside this change.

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
with unconstrained bounded buffer contents on failure. A zero result does not
promise termination, including when the size is zero. The XSI `strerror_r`
returns zero on success and EINVAL or ERANGE on failure. `ttyname_r` and
`getlogin_r` return zero or a positive error number; failed buffers are
unconstrained within the supplied range.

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
measurements, not statistically robust performance conclusions. Complete test
results are in `/tmp/1445-REPORT.md`; the requested report directory was
read-only in this session.

The change adds 200 source lines and removes six obsolete test metadata lines.
The requested configure initially failed because the shared dependency cache
has no Rust compiler and downloads are unavailable. The existing local Rust
1.100.0 compiler uses LLVM 23.1.5; setting RUSTC_EXECUTABLE to that compiler
allows the otherwise requested configuration and build to succeed.

Final ctest validation: each requested split reported `100% tests passed,
0 tests failed out of 2060` (98.37 and 102.13 seconds), with two and three
skips respectively. The focused run reported `100% tests passed, 0 tests
failed out of 17` (9.94 seconds). `git diff --check` passed.

Follow-up issues: GNU strerror_r interface support; exact text and format semantics beyond these buffer contracts.

In review the `inet_ntop` model was narrowed to its real contract: the text
is 7 to 15 bytes for IPv4 and 2 to 45 for IPv6, under INET_ADDRSTRLEN and
INET6_ADDRSTRLEN, and the call fails with ENOSPC exactly when the text and its
zero do not fit. With a text of any length below the given size, copying an
IPv4 address from a 64-byte buffer into an INET_ADDRSTRLEN one was reported
as an overflow it cannot be (`buffer_inet_ntop_fits.c`).
