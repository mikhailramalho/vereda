# Checked snprintf: the supplied bound (#884, first part)

`__snprintf_chk(s, n, flag, slen, ...)` and `__vsnprintf_chk`, which
`_FORTIFY_SOURCE` calls in place of `snprintf`, abort in glibc
(`__chk_fail`) when the caller's bound `n` is larger than `slen`, the size
the compiler knows for `s`, before reading the format or writing anything.
The models ignored `slen`, so a call such as `__snprintf_chk(b, 8, 0, 4,
"x")` on an 8-byte `b` went on and returned, where the native program
stops.

Both now call `__chk_fail` (bodyless and noreturn, so the path ends there)
when `n > slen`, and otherwise format as before. The stores still go
through the ordinary memory checks, so a bound that is too large for the
real object still gives an out-of-bounds write. Nothing is written before
the abort, as in glibc.

Five `snprintf_chk_*` tests at `-m32` and `-m64` (the direct and `va_list`
entries with `n > slen`, and `n == slen`); the two safe ones failed on main.
The 58 imported printf-family configurations keep their verdicts and times.
The own suite passes (2,467).

Still open under #884: `__sprintf_chk`'s `slen` limit on the output, `%n`
in a writable format with a positive flag, positional argument validity,
the `va_list` forms of the rest, and the stream entries' error effects.
