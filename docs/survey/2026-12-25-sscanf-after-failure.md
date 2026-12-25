# What sscanf stores after a field that does not match

`sscanf(b, "%d%[^,]", &v, w)` with at most n characters in b and w of n bytes
is safe: `%d` takes at least one character, so the rest and its zero fit. With
40 symbolic bytes Vereda reported a write into a w of no bytes, for an empty b.

The reader that parses the source byte by byte already stops at the first field
that does not match and counts what each field took. It declined this input
twice, and the fallback, which picks the result and each field's length without
looking at the source, answered instead.

First, it looked for the end of the string only among bytes that fold to zero.
After `b[n] = 0` with a symbolic n none does. It now asks the solver whether
some byte left in the object is always zero, as it did for an object of
symbolic size.

Second, with an integer field it declined more than 32 symbolic bytes, because
it did one step of 64-bit arithmetic for each byte. That count is gone. Zeros
in front of a number add nothing, and after them the type's largest value says
how many digits can matter (20 decimal ones for 64 bits); any digit after those
overflows. So the arithmetic depends on the type and the field width, not on
the length of the string. The cursor has the bits the string's length needs
instead of a pointer's, and each step has the bits its digits need.

An argument of main is the exception. Its block has 4,096 bytes because the
walk chose so, and nothing in the program says where the spaces and digits of a
number stop. Unless the program put a zero in it earlier, an integer field
there keeps the fallback. Reading all those bytes was the cost of a first
version of this change: scanf_unknown_source_false took 8 s of CPU time instead
of 0.3 s.

Comparing with native runs showed two errors that the reader had for short
strings too: `%%` did not skip spaces (C17 7.21.6.2p8), and C23's `%i`, which
glibc calls `__isoc23_sscanf`, did not read a 0b prefix. Both are fixed.

An input with `%f` or `%ls`, or with no zero on some path, keeps the fallback.

## Measurements

CPU seconds for `sscanf(b, "%d", &v)` on N symbolic bytes. "Safe" asserts that
v is unchanged without a match and 7 for "7x"; "false" asserts v is not 1234.

| N | Safe, before | Safe, after | False, before | False, after |
| --- | --- | --- | --- | --- |
| 40 | FAILED (wrong), 0.2 | SUCCESSFUL, 0.3 | FAILED, 0.2 | FAILED, 0.4 |
| 128 | FAILED (wrong), 0.2 | SUCCESSFUL, 0.5 | FAILED, 0.2 | FAILED, 0.9 |
| 512 | FAILED (wrong), 0.2 | SUCCESSFUL, 2.0 | FAILED, 0.2 | FAILED, 11.8 |

Vereda was compared with native runs under ASan and UBSan on 37 formats (all
integer conversions and lengths, widths, `%n`, `%[`, `%s`, `%c`, `%%`,
suppression, failures in the middle), 25 random strings of up to 47 characters
each, at 32 and 64 bits, in C17 and C23. The string was symbolic. Every stored
value and result agreed, and one changed expected value was refuted each time.

Follow-up issues: none
