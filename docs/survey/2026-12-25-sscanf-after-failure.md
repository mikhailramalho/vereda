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

Second, with an integer field it declined more than 32 symbolic bytes, for the
cost of the digits' arithmetic. Past that bound an integer field now stores any
value, as the fallback does, and only the arithmetic is left out: which fields
match, where each starts and ends, and the result stay exact.

An integer field past the bound can thus still store a value its digits do not
give. In a thread, such an input is declined as before, and so is one with
a conversion the reader lacks (`%f`, `%ls`).

## Measurements

The program above, by the size of b. Before, each was FAILED in under 0.1 s.

| Bytes | Verdict | Total seconds |
| --- | --- | ---: |
| 40 | SUCCESSFUL | 0.6 |
| 128 | SUCCESSFUL | 4.3 |
| 512 | SUCCESSFUL | 60 |
| 1500 | SUCCESSFUL | 227 |

Compiled with ASan and UBSan, the program ran clean on 20,000 random inputs for
each n below 40, and the twin with one byte less overflowed.

Of 60 sv-benchmarks tasks with an integer sscanf field (30 of them Juliet's),
41 gave the same verdict before and after, 11 timed out at 60 s in both
and 8 do not compile. One of the 41 is wrong in both, a memory-tracking
violation reported in a Juliet task expected to be safe. None got more than 3 s slower.

Follow-up issues: none
