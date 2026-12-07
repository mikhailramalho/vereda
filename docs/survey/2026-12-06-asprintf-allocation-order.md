# asprintf: allocation failure and %n ordering (#939, #936)

`vasprintf` in `models/printf.c` formatted twice: a sizing pass that ran every
`%n` store before the allocation, then an output pass that read the sources
again, after those stores could have changed them. It also took the old
narrowing path for wide strings, so an encoding error never gave EILSEQ. Main
4abdd3d1 reproduced all three known bugs (`asprintf_allocation_order`,
`asprintf_wide_failure`, and #936's `asprintf_wide_alias`).

On native glibc (64-bit), `asprintf(&p, "%300c%n%ls%n", 'A', &before, w,
&after)` with `w = {0x100, 0}` returns -1 with EILSEQ and `before == 300`. With
malloc/realloc made to fail while the output grows, it returns -1 with ENOMEM
and `before == 7`. Both leave `after == 7` and `p` null. Both outcomes also ran
under ASan/UBSan with an allocation shim. No 32-bit run: the 32-bit ASan
runtime is missing.

## The model

`vasprintf` now formats once, through the bounded path `vsnprintf` uses, into
an object whose size is a fresh value. At the end it assumes that size equals
the text's length plus one. Each `%n` store happens once, after the text before
it, and no source is read twice. The object ends up exactly `len + 1` bytes, so
a read past the result's terminator is still a bounds violation. Every write
during formatting is guarded by the size, so paths the final assumption drops
can raise no check of their own.

Before each conversion an allocation may fail, under the allocator's own
policy (so `--force-malloc-success` applies). On that path the conversion and
everything after it do not run. The final allocation may also fail after the
last conversion. This allows more failure points than glibc's buffer sizes
give, but it keeps the effects before each failure exact. Failing between two
literal characters has no effect that failing at the next conversion lacks, so
there is no probe there. A failure frees the object, sets `*p` to null and
returns -1, with errno ENOMEM or, for an encoding error, EILSEQ.

## Rejected: a growing buffer

A first version wrote into a heap buffer grown with `realloc` and probed the
allocator before every format character. It was right, but the `%300c` tests
did not finish: `asprintf_allocation_order_false` ran out of memory at 3.3 GB
(4 GiB test limit) or timed out at 300 s, where main takes 40 MB. The one-pass
model above answers it in 51 MB.

## Tests

The known bugs become CORE tests with safe and `_false` counterparts at `-m32`
and `-m64`: allocation ordering, wide failure, wide source aliasing (#936),
the `va_list` entry point, and the checked `__asprintf_chk`/`__vasprintf_chk`
entry points. All 165 printf-family tests pass, including the imported ones.
