# Keep the reads InstCombine folds out of library calls

`strlen(s) == 0` on an array with no zero gave `VERIFICATION SUCCESSFUL`
(#2676). InstCombine may take a string to end, so it turned the call into a
test of the first byte before the walk, and the overrun was gone.

These folds make fewer reads than the call, seen in LLVM 23:

| call | becomes |
|---|---|
| `strlen(s) == 0`, `strnlen(s, n) == 0`, `wcslen(s) == 0` | a test of the first element |
| `strchr(s, c) == s`, `memchr(s, c, n) == s` | a test of the first byte |
| `strcmp(s, s)`, `strncmp(s, s, n)`, `memcmp(s, s, n)` | 0 |
| `strstr(s, t) == s` | a `strncmp` |
| `strcspn(s, "")`, `strpbrk(s, "b")` | `strlen`, `strchr`, folded again |
| `strcat(s, "")`, `strncat(s, t, 0)`, `strcpy(s, s)`, `stpcpy(s, s)` | `s`, or its end |
| `strlen("abc" + i)`, `memchr("abc", c, n)` | a formula in `i` or `n`, with no bound on them |

The uses that trigger a fold may appear only while InstCombine runs, so the
rule looks at the operands, before the first InstCombine. A call to a modelled
function keeps the fold when the bytes it reads are constant and hold the
zero, or the whole size, at a constant offset; the comparisons keep it when
that is true of one operand, since the two then differ and the other side is
read by a `memcmp` LLVM makes only when it has the bytes. That `memcmp` may
become loads, which go when nothing needs the result, so an unused comparison
does not keep the fold. Every other call is
marked `nobuiltin` and goes to its model, which makes each read. Constant
strings fold as before.

A separate check of the string before the call was not used: it would walk
every string twice.

With the fold gone, `memchr(s, c, 5)` on four bytes still passed: the walker
reads a range of constant size whole, and only `memcmp` had a check of its
length. A `memchr` whose constant size may leave the object now runs the
model's loop, as one whose size is not constant already did.

A call with an unused result now reaches the walk too, so a `memchr`, `strlen`,
`strcmp`, `strchr` or `memcmp` through a pointer to an expired local or a freed
block is reported. For expired locals this needs the lifetime checks of #2700.

The mark is set only when the property counts memory accesses, so
unreach-call runs do not change.

The answers were compared with runs under `-fsanitize=address -fno-builtin`:
25 calls, each on a global array with and without a zero. They agree but in
three places. AddressSanitizer does not report `stpcpy(s, s)` past the array; it
reports `strcpy(s, s)` as overlapping even when the string ends; and it misses
a `strlen(s)` with an unused result, which clang drops because glibc declares
the function pure.

Follow-up issues: none
