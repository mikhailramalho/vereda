# Alignment of struct copies

## Cause

`--ub-alignment-check` passed a struct copied through a misaligned pointer
(#2599), 32- and 64-bit. Clang makes the copy a memcpy, and `checkAlignments`
looked at a memcpy only where one side claimed less alignment than the other
side's aggregate needs, the case of #337. When both sides claim the struct's
alignment, as for a copy through a pointer variable, nothing checked the claim.
A memcpy in a Rust or plain IR module had no check at all.

The first restriction came with #343, which searched for the alignment clang
drops and left the alignment it states aside. The second is there because the
search guesses from clang's IR shapes, which other compilers do not follow.
Neither is a reason to skip a stated alignment.

## Fix

Both sides of every memcpy and memmove are now checked for the alignment they
claim, as loads and stores are. The recovery of a dropped alignment stays, for
clang modules only.

The claim is what `-fsanitize=alignment` checks. On clang 23 at -O0, with a
misaligned pointer `p`:

| source | claim for `p` | sanitizer | before | now |
|---|---|---|---|---|
| `s = *p`, `*p = s`, `s = p[1]`, `*p = f()` | 4 | reports | passes | fails |
| `s = u->member`, `s = h->member` | 4 | reports | passes | fails |
| `__builtin_memcpy(&s, p, n)`, `p` a `struct S *` | 4 | reports | passes | fails |
| the same with `(void *)p` or `(char *)p` | 1 | silent | passes | passes |
| packed struct, member of a packed struct | 1 | silent | passes | passes |
| `memcpy(&s, p, n)` | library call | silent | passes | passes |

The last row holds because the front end passes `-fno-builtin-memcpy`. The
sanitizer reports a typed `__builtin_memcpy` of zero bytes too, and so does
the check.

rustc states a place's own alignment: 1 for a packed struct that is moved or
transmuted, and the pointee type's for `*p`. In LLVM IR a memcpy whose pointer
misses its `align` is undefined, so the rule needs no knowledge of the
compiler.

## Results

The 4,097 C and Rust tests that expect `VERIFICATION SUCCESSFUL`, run with
`--ub-alignment-check`, give no alignment failure that was not there before.
Of 180 transmute harnesses of the Rust standard library, the 18 that read an
aligned array out of a packed struct went from passing to failing, and the
other 162 keep their verdict. Their total time went from 447 s to 486 s.

## Known gaps

A struct passed by value straight from a misaligned pointer is checked when it
goes in registers and not when it goes on the stack (`byval`); the sanitizer
reports neither. A misaligned memset is not checked, as in the sanitizer.

Follow-up issues: none
