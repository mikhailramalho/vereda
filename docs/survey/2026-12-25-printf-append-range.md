# Formatted integers store only where the text can reach

`snprintf` and `sprintf` with integer conversions are walked byte by byte.
Each conversion appends up to six pieces: spaces, a sign, a prefix, zeros,
digits and spaces again. For each piece the walk went over every byte left in
the destination, tested whether the piece covers it, and stored to it unless
that test folded to false.

With a symbolic length the test did not fold. The padding is
`max(width, text) - text`, a difference that wraps as far as ranges can tell,
so the length has no range after the first conversion.

The whole conversion writes `max(width, text)` bytes, and that has a range.
The walk now adds up the least and the most each literal byte and conversion
can write on this path, and a piece visits only the bytes from the least length
before its conversion to the most length after it. It also stops at the most
the size argument can be. No path that reaches the call could write the bytes
left out, so the memory after the call stays the same. The checks of the first
and last byte of each piece, the terminator and the returned length do not use
these bounds. After a conversion with no known range, or a sum past 64 bits,
every byte is visited as before.

User instructions, in billions, at `--unwind 40`; every verdict is SUCCESSFUL
in both columns. The width `w` is 0 to 9 and the values are unknown, unless
stated.

| Destination | Format | Before | After |
|---|---|---:|---:|
| 32 bytes | `%*d%*d%*d` | 1.27 | 1.22 |
| 1,024 bytes | `%*d` | 1.87 | 0.13 |
| 1,024 bytes | `%*d%*d%*d` | 7.02 | 0.94 |
| 16,384 bytes | `%*d` | 24.84 | 0.12 |
| 4,096 bytes | `%*d%.*d`, `w` from -9 to 9 | 14.09 | 14.16 |

The last row shows what is left: the magnitude `v < 0 ? -v : v` of a width of
either sign gets no range, so the walk still visits the whole buffer.

These are small programs written for the purpose. The effect on benchmark tasks
was not measured.

Follow-up issues: none
