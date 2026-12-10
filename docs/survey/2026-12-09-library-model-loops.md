# Library model loops that raise the bound (#1241)

2026-12-09, main at a6952a15. Issue #1241 lists four places where a loop in
`models/*.c` either forces incremental BMC to a higher bound, which every
loop of the program is then unwound to as well, or does the same work twice.
Each was measured with a small probe before any change; two were changed
whole, one in part, and one not at all. The machine was loaded, so the
numbers that matter are the bounds and the ratios.

## sprintf's integer conversions: changed

The digits came from a loop that ended on `v < base`, and were copied by a
second loop starting at a symbolic place. No bound below the longest text
proves either has ended. The steps are now written out, one per digit the
argument's type can have in the base (22 at most, 64 bits in base 8), each
guarded by that count, so a literal format folds away the steps its type
does not have, and the conversion has no loop.

| probe | before | after |
|---|---|---|
| `snprintf(b, 32, "%ld", nondet)` | 20 bounds, to k = 38 | 2 bounds, to k = 2 |
| the same, `-m32` | 11 bounds, to k = 20 | 2 bounds, to k = 2 |
| `"%x %o"` of two nondet unsigned | 9 bounds, to k = 16 | 4 bounds, to k = 4 |
| `"%d"` twice in a loop, lengths asserted | 11 bounds, to k = 20, solve 3.2 s | 3 bounds, to k = 3, solve 1.2 s |
| `"%12d\|%-8x\|%.6u"` | 11 bounds, to k = 20 | 5 bounds, to k = 12 |

The last row stops at 12 because the padding loop runs `width` times; see
the follow-ups. A fixed-count loop, the issue's first suggestion, was also
tried: it took the `%ld` probe to k = 32 in 6 bounds, since a loop with a
known count still needs the bound to reach that count.

## qsort: changed

The swap was a loop over an element's bytes. It is now three `memcpy` calls
through a buffer of one element. Sorting four elements of 16, 32 and 64
bytes went to k = 32, 64 and 128 (6, 7 and 8 bounds); all three now stop at
k = 4, the number of elements, in 3 bounds.

## tolower and toupper by formula: not changed

The issue expected the table read at a symbolic index to cost more than the
formula. It does not. `strcasecmp` and `strncasecmp` of two nondet strings:

| length | table (as is) | formula, results in locals | table, results in locals |
|---|---|---|---|
| 8 | solve 0.03 s | 0.08 s | 0.05 s |
| 16 | 0.05 s | 0.29 s | 0.12 s |
| 32 | 0.09 s | 0.72 s | 0.44 s |

Calls to `tolower` and `toupper` alone, on 4 to 32 nondet values, cost the
same either way (0.15 s against 0.18 s at 32). Nothing was changed.

## Second per-character loops: changed where it measured

| function | probe | before | after |
|---|---|---|---|
| strlcpy + strlcat | 16-byte nondet string | solve 3.6 s, 102 MB | 2.0 s, 57 MB |
| | 32 bytes | 125 s, 384 MB | 21 s, 141 MB |
| wcslcpy + wcslcat | 8 wide characters | 4.7 s | 6.0 s |
| | 16 | 145 s, 451 MB | 82 s, 259 MB |
| `__strcpy_chk` | 8, 16, 24 bytes | k = 7, 15, 23 | k = 1 each |
| `%s` in snprintf | 8, 16, 32 bytes | solve 0.07, 0.28, 1.12 s | 0.07, 0.27, 1.11 s |
| strxfrm | 8, 16, 32 bytes | 5, 6, 7 bounds, solve 0.01, 0.02, 0.05 s | 8, 16, 32 bounds, 0.01, 0.05, 0.19 s |

strlcpy, strlcat, wcslcpy, wcslcat and `__strcpy_chk` now copy with one
`memcpy` (`wmemcpy` for the wide forms) of the length already known. No
test's expectation had to change. `%s` shows no difference and strxfrm got
slower (with its copy loop the bound doubled, to twice the length; without
it the bound climbs one step at a time to the length, and the reason was
not looked into), so both were left as they are.

## Equality with glibc

Every changed function was compiled natively under another name next to
glibc's, with ASan and UBSan, and compared: 16 million snprintf calls
(d, i, u, o, x, X and p with every length, flag set, width and precision
form, edge and random values, eight capacities; also at `-m32`, there with
trapping UBSan only, as this LLVM has no 32-bit ASan runtime), and 1.5
million calls of the string functions and qsort (every source length to 40
against every size to 44 in buffers of exactly the size given, element
sizes 1 to 257). No difference. The harness also showed two differences
the models have always had: `%+p` and `% p` print a sign in glibc and none
in the model, and glibc's `tolower` and `toupper` map -128..-2 to the
unsigned byte where the model returns the argument.

Follow-up issues: a loop whose count is concrete at walk time (the format
loop of printf, one step per character of the format, 51 bounds for a
50-character literal; its padding loops, `width` steps; any constant loop
under a symbolic guard) still needs the bound raised to its count, one
bound at a time when SCEV has no constant maximum, and the walker could end
such a loop by folding without charging the bound. strlen, strcpy and the
other single loops of `models/string.c` raise the bound to the string's
length the same way. The division chain of a 64-bit decimal conversion is
the solver's cost once the loop is gone (`"%ld:%5d:%x"` of nondet values
three times in a loop, with the lengths asserted, does not finish in 200 s
before or after). `%+p` and `% p` lack glibc's sign. `tolower` and `toupper`
differ from glibc on -128..-2.
