# printf counts: grouping in any locale, checked strings, %ls, %m, setlocale "C" (#1390)

After #1418, at main c253136c, a `%n` count was still unconstrained after
these conversions, so `assert(n >= 0)` after them gave a wrong FAILED: the
grouping flag outside the C locale, `%s` of a string whose end is not a
byte known to be zero, `%ls` and `%S`, and `%m`. `setlocale` with "C" or
"POSIX" also dropped the C locale's one-byte decimal point. The safe twins
of the new tests below all failed there.

## Grouping outside the C locale

glibc takes the thousands separator from LC_NUMERIC. Its `localedef`
(`locale/programs/ld-numeric.c`) refuses a `thousands_sep` of more than one
character ("value for field `thousands_sep' must be a single character";
`lenwc` counts the terminator), and a character's bytes in a charmap are
held in `charcode.bytes[16]` (`linereader.h`: "no single character in any
character set uses more than 16 bytes"), so a separator is at most
MB_LEN_MAX (16) bytes, the bound #1380 already took for the decimal point.
A `grouping` value is between 1 and 126 (0 and -1 end the grouping), so
there is at most one separator after each digit but the last. The integer
bound becomes `n + 16 (n - 1)` for `n` the larger of the digit count and
the precision, and for `%f` and `%g` the same on the integer part (309 or
4933 digits for `%f`, at most the precision for `%g`, whose `f` style has
at most P integer digits). `%e` and `%a` have one integer digit, so no
separator. glibc 2.42 in en_US.UTF-8 also groups `%o` and `%x` (`%'x` of
0x12345678 prints `12,345,678`), which POSIX leaves undefined and the
integer bound covers; it does not group a precision's zeros (`%'.10d` of
12345 prints `0000012,345`), which the bound allows for anyway; it
ignores the flag for `%p` and `%s`.

## %s of a string with no known end

#1418 did not bound a string by its object's size because a bodyless call
did not check that the string ends in its object. `stringRead` now does
(#1472): when it runs for a `%s` (no wide conversion before it, a constant
precision or none, `--uninit-check` off) and access checks count, a string
that does not end in its object fails `dereference failure: array bounds
violated`. So on every path where the check holds the string has at most
`size - offset - 1` bytes, and that is now the bound when the object's size
and the offset are constants. A known zero byte still gives the tighter
bound first. Without the check (assertion-only properties, `--no-pointer-check`)
the old rules stay, so a program that reads past its object is not given a
bound it does not have (case 2 of `printf_n_string_false.c` fails the
bounds check; natively ASan reports a stack-buffer-overflow).

## %ls

C17 7.21.6.1p8: with a precision, a wide string writes no more than that
many bytes, which is the bound now. Without one, a wide string whose object
is constant and live is read like a narrow one: the first wide character
known to be zero ends it, and each character before it writes at most
MB_LEN_MAX bytes. A wide string whose end is not known stays open: no check
reads a `%ls` argument to its end, so the object's size would prove
assertions for programs that read past it.

## %m

glibc prints `strerror(errno)`, translated through LC_MESSAGES. In the C
locale (and in "POSIX") gettext returns the English text, ignoring
`LANGUAGE`. Over every errno value from -100000 to 100000 and INT_MIN and
INT_MAX, glibc 2.42 gives at most 49 bytes ("Invalid or incomplete
multibyte or wide character", EILSEQ), and 25 for a number it does not know
("Unknown error -2147483648"); `printf("%m%n")` stores 49 for EILSEQ. So
`%m` counts at most 49 bytes (or its precision) while the messages locale
is known to be "C": the setlocale model records it in the new
`__vereda_c_messages`, read as `__vereda_c_numeric` is. Another locale's
catalog can hold a message of any length, so there it stays open.

## setlocale with "C" or "POSIX"

The locale argument is read from the IR: the model compares it with "C"
and "POSIX" byte by byte, without a loop so that no unwinding bound is
needed, and a constant string folds the comparison. Both name the C locale
(C17 7.11.1.1p3, POSIX), which cannot fail to be selected, so the call now
sets the C-locale flags of its categories (LC_CTYPE, LC_NUMERIC,
LC_MESSAGES, all for LC_ALL) back to true instead of clearing them; any
other name, "" and "C.UTF-8" included, clears them as before. strcoll is
unchanged. A locale string that is not constant leaves the comparison
symbolic, so the flag does not fold to true and no C-locale bound is used.

## Checks

At main the safe twins all FAILED; with the change they are SUCCESSFUL at
`-m32` and `-m64`, and every `_false` case FAILED before and after, by
its assertion except case 2 of `printf_n_string_false.c` (array bounds).
Natively (clang 23, glibc 2.42, ASan and UBSan on LP64, no sanitizer on
ILP32) the safe twins pass, and the `_false` cases fail their assertion
with the nondet values set to reach the bound, except case 2 of
`printf_n_c_locale_false.c` and `printf_n_errno_message_false.c`, which
pin a bound that is dropped ("C.UTF-8", and "" here selecting English
messages) and pass natively. Cases 2, 6 and 7 of
`printf_locale_counts_false.c` pinned the gaps closed here; they now
assert the bound (`n < 3`, `n <= 11`), which fails natively in en_US.UTF-8.

Follow-up issues: none filed (agent rule). Left open: a check that a `%ls`
argument ends in its object, which would allow the size bound for it; a
string whose object size or offset is symbolic (`malloc(n)`), which needs
a symbolic upper bound in the count interval; `%m` outside the C messages
locale, which has no bound.
