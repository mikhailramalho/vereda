# %+p, % p and tolower/toupper of a negative char follow glibc

2026-12-10. Issue #1327: differential tests against glibc 2.42 on x86-64 found
two places where the C library models gave another value.

## %+p and % p

C leaves the `+` and space flags undefined with `%p` (clang's `-Wformat` says
so). glibc prints a non-null pointer as `%#x` does and honours both flags; the
null pointer prints as `(nil)` with no sign. A native run gave:

| format | 0x1234 | null |
|--------|--------|------|
| `%p` | `0x1234` | `(nil)` |
| `%+p` | `+0x1234` | `(nil)` |
| `% p` | ` 0x1234` | `(nil)` |
| `%+ p` | `+0x1234` | `(nil)` |
| `%+9p` | `  +0x1234` | |
| `% -9p` | ` 0x1234  ` | |
| `% 10p` | | `     (nil)` |

The model printed no sign. `models/printf.c` now sets the sign for `%p` as it
does for `%d`; the null case already went through the string path and is
unchanged.

## tolower/toupper of -128..-2

C defines the <ctype.h> functions only for EOF and the values of unsigned char
(C17 7.4p1), so `tolower(-100)` is undefined. glibc's tables run from -128 to
255 so that a plain signed char works: for -128..-2 the case tables hold the
entry of the same byte as unsigned char, which in the C locale is the argument
plus 256 (`tolower(-100) == 156`), and EOF maps to EOF. Outside -128..255 the
functions return the argument. A native loop over -128..255 confirmed this for
the functions and for the tables behind `__ctype_tolower_loc` and
`__ctype_toupper_loc`.

The model returned the argument itself for -128..-2. Its tables now hold the
argument plus 256 there, which fixes the functions and the macro path alike.

The call is not reported as undefined behaviour. clang's ASan and UBSan stay
silent on it (the read is inside glibc's table), and the project follows the
sanitizer. The models that do report a bad library call (`pclose` of a stream
not from `popen`, for one) each have their own hook in the walker; a check for
<ctype.h> arguments would be a new one and was not added.

## The other <ctype.h> models

The class table (`__ctype_b_loc`) and the `is*` functions already agree with
glibc for -128..-1: no class in the C locale. Nothing to change.

Tests: `tests/vereda/lib_sprintf_pointer_sign.c`,
`tests/vereda/lib_ctype_negative.c`.
