# Counts after pointer, string, wide and floating printf conversions (#1132, #1273)

After #1277, at main 8a469921, `printf("%s%n", "ab", &n)` with `n` initially
zero still failed `assert(n >= 0)`, and so did `%p`, `%lc`, `%f`, `%e`, `%g`,
`%a` and `%Lf`: any conversion but an integer one or `%c` left the stored
count unconstrained.

## A fallback that was not adopted

The first idea was one rule for every such prefix: a count between the lower
bound and INT_MAX, or the target unchanged after an output error. glibc 2.42
on this machine refutes it. Once the count passes INT_MAX the call does not
stop: it returns -1 with EOVERFLOW and `%n` stores -1.

| Call (targets set to -7 first) | Return | Stored |
|---|---|---|
| `fprintf(f, "X%.*d%n", INT_MAX, 0, &n)` | -1 | `n = -1` |
| `fprintf(f, "%d%2147483647c%n", 1, 1, &n)` | -1 | `n = -1` |
| `fprintf(f, "%s%n%lln%hhn%hn", s, ...)`, `s` of INT_MAX+10 chars | -1 | `n = -1`, `ll = 4294967295`, `hh = -1`, `h = -1` |
| `fprintf(f, "%s%nX%n", s, &n, &n2)`, `s` of INT_MAX chars | -1 | `n = 2147483647`, `n2 = -1` |
| `snprintf(NULL, 0, "%s%n", s, &n)`, `sprintf(out, "%s%n", s, &n)` | -1 | `n = -1` |
| `fprintf(f, "%.*f%n", INT_MAX, 1.0, &n)` | -1 | `n = -1` |

C17 7.21.6.1 does not say what `%n` holds then: paragraph 8 says only "the
number of characters written to the output stream so far", paragraph 14
that the function returns that number or a negative value on an output or
encoding error. So a prefix with no upper bound can leave a negative count,
and `assert(n >= 0)` after `%s` of an unknown string must keep failing. Cases
6 and 7 of `printf_integer_counts_false.c` are right for the same reason.

## What was adopted

Each conversion below gets a range of bytes before padding, fed to #1277's
interval, so the count is constrained only when the whole prefix stays at or
below INT_MAX. As there, this needs a genuine libc declaration, a constant
field width and no grouping flag, and an output error before `%n` leaves the
target as it was.

| Conversion | Fewest | Most | Reached by (glibc 2.42, LP64 and ILP32) |
|---|---|---|---|
| `%p`, no precision | 3 (`0x1`) | 2 + 2 × pointer bytes, + 1 with `+` or space | `(void *)-1`: 18 and 10; `%+p`: 19 and 11; null is `(nil)`, 5 |
| `%s` of a constant string | its length, cut at a constant precision | the same | `"hello"`: 5 |
| `%s` with a constant precision p | 0 | p | |
| `%lc`, `%C` | 0 | 16 (MB_LEN_MAX) | ASCII: 1 |
| `%f` | 1 | 1 + D + point + p | `-DBL_MAX`: 317; `-LDBL_MAX`: 4941 |
| `%e` | 1 | 2 + point + p + X | `-DBL_MAX`: 14; `-LDBL_MAX`: 15 |
| `%g` | 1 | 1 + max(p, 1) + 16 + X | `-DBL_MAX`: 13 |
| `%a` | 1 | 5 + point + p + X | `-DBL_MAX`: 24; `-LDBL_MAX`: 27 |

`%p` is implementation-defined (C17 7.21.6.1p8); the bound is glibc's, which
the models follow. For the floating rows, p is the constant precision, 6 by
default (for `%a` the digits that make the value exact: 13 for double, 15
for x87 extended, 28 for binary128), and a negative precision counts as none
(7.21.6.1p5). D is the integer digits of the largest finite value: 309 for
double (DBL_MAX is about 1.8e308) and 4933 for x87 extended and binary128
(LDBL_MAX is about 1.19e4932). X is the exponent with its letter and sign:
`e+308` and `e-324` need 5 bytes for double, `e-4951` needs 6 for long
double; in `%a`, after `p`, `+1023` and `-1022` need 5 and `+16380` and
`-16385` need 6. The 1 in front is the sign, the 5 of `%a` is the sign, `0x`,
one digit and `p`. For `%g` the `e` style writes max(p, 1) digits and the
exponent, and the fixed style, used for exponents from -4 up to p, at most
`0.000` and p digits, which is one byte less. Infinities and NaNs take at
most 4 bytes. The point counts when p is not zero or `#` is given (always
for `%g`), as 16 bytes, MB_LEN_MAX, because the locale chooses it; in the C
locale it is one byte, so the bounds above are 15 more than what glibc
reaches there. `maxima` probes also checked `%#.0f`, `%#.0e`, `%.0a`,
`%.20a` of the smallest subnormal, and `%.0La` of values that round up.

Left unconstrained: `%s` of an unknown string, a width or precision that is
not a constant, the grouping flag (the separator belongs to the locale),
`%m`, `%ls`, double-double long double, and any conversion character the
parser does not know. A format with a `$` never reaches `printed`: the
caller treats it as an unknown call, and
`printf_conversion_counts_false.c` case 14 pins that.

## Checks

`printf_conversion_counts.c` passes at both widths (it failed before), and
natively under ASan and UBSan on LP64; ILP32 ran without sanitizers, as this
clang has no 32-bit runtime. Of the 14 cases of
`printf_conversion_counts_false.c`, 12 fail an assertion natively with the
nondet values set to the largest pointer, `-DBL_MAX` and `-LDBL_MAX`; case 5
(unknown string) and case 13 (symbolic precision) pass natively and fail in
Vereda because the count may pass INT_MAX. A locale with a multi-byte
decimal point was not installed here, so the 16-byte point was not checked
natively.
