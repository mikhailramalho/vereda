# printf counts: C-locale point and grouping, strings with a known end (#1390)

After #1380, three prefixes before a `%n` still gave no exact bound in a
bodyless printf: a `%s` of a string that is not a constant, the grouping
flag, and floating output, whose decimal point counted as 16 bytes.

## Strings

The plan was to bound `%s` by the object's size minus the offset, on the
ground that a string not ending inside its object is already a bounds
violation. It is not: Vereda reports

```c
char s[2] = {'a', 'b'};
printf("%s\n", s);   /* also puts(s) */
```

as SUCCESSFUL, while ASan reports a stack-buffer-overflow. A bodyless
output call does not check the strings it reads. With the size as a bound,
`assert(n <= 1)` after `printf("%s%n", s, &n)` would then be proved for a
program that prints more. So the bound adopted is narrower: the string ends
at the latest at the first byte, from the pointer on, that the state
before the call knows to be zero. This needs a pointer with a constant
object, offset and size, into a live object (the conditions of
`strlenFunction`), and at most `Memory::MaxBytes` bytes to look at; the
bytes are read only when another conversion follows in the format. A string
whose end is known only symbolically (`if (s[3]) return 0;`) still has no
bound; a check that a `%s` argument is terminated would allow the size
bound for it.

## Numeric locale

glibc takes the decimal point and the separators of the `'` flag from
LC_NUMERIC. A program starts in the "C" locale (C17 7.11.1.1p4), where the
point is one byte and there is no grouping: glibc 2.42 prints
`%'d` of INT_MIN in 11 bytes and `%'.2f` of -1234567.5 in 11, and 14 for
the former under en_US.UTF-8.

The numeric locale is known to be "C" when both hold, as for the wide
conversions' LC_CTYPE: no call to a bodyless function outside the C library
that may write other memory has been walked (`localeUnknown`), and the
model of `setlocale` has not been called with a locale for LC_NUMERIC or
LC_ALL, which the new model variable `__vereda_c_numeric` records. The
variable is read from the state before the call and must fold to true, so
a call on one branch only is enough to lose the bound. Any non-null locale
argument counts, "C" and "POSIX" included: telling them apart needs a
string comparison in the model, and was left out.

Then the point counts as one byte, which makes the floating bounds of
#1380 the lengths glibc reaches (317 for `%f` of -DBL_MAX, 14, 13 and 24
for `%e`, `%g` and `%a`), and the grouping flag no longer drops the bound
of an integer or floating conversion. Otherwise both are as before.

`sprintf` and `snprintf` have bodies (`models/printf.c`) and count there;
this change is for the bodyless calls `printed` handles.

## Checks

`printf_locale_counts.c` passes at both widths (its string, floating and
grouping assertions failed before) and natively under ASan and UBSan on
LP64, and without sanitizers on ILP32. Of the 8 cases of
`printf_locale_counts_false.c`, the four where a bound is reached (1, 3, 4,
8) fail their assertion natively; the four that pin an open count (2: end
known symbolically; 5, 6, 7: setlocale called, in 7 on one branch) pass
natively and fail in Vereda.

Left for #1390: `%ls` and `%m`, a string whose end is not a known byte, and
setlocale with "C" or "POSIX".
