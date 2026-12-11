# Bytes of an access at a choice of two constant pointers

Issue #1079: a safe program whose pointer cycles between `a`, `a + 1` and `b`,
all zero, gave VERIFICATION FAILED at `--unwind 2` and `--unwind 3` (-m64).

## Cause

`Memory::prepare` moves the known bytes of the objects an access may hit into
the arrays, except when the pointer is a constant or a choice of two constants
(`Terms::split`): `readByte` and `writeByte` then take each side of the choice
and use the known bytes directly.

That decision was made once, on the pointer of the access, while every later
byte was read or written at `bytePtr(p, i)`, built by `advance` as
`concat(object(p), offset(p) + i)`. `Terms::ite` reuses an existing ite on the
negated condition when one is there, so the object of `ite(!c, a + 4, b)` can
come out as `ite(c, b, a)` while the offset stays `ite(!c, 4, 0)`. The concat
of the two is not a choice `split` recognises, so bytes 1 to n-1 went to the
arrays, which did not hold the object's bytes: the known ones were never
flushed.

A load then read unconstrained array bytes (the wrong FAILED of the issue). A
store wrote bytes 1 to n-1 to the arrays and left the older known bytes in
place, so a later read at a constant pointer saw the old value: a wrong
VERIFICATION SUCCESSFUL (`choice_bytes_store_false`).

The smallest program needs an earlier load through `c ? a : b`, which creates
the ite the object later reuses, then an access through `p == a ? a + 1 : b`.
`b` has 12 bytes so that its memset makes it a separate object; with two
arrays of 8 bytes the fold in `load` answers before `prepare` and hides the
load side.

## Fix

`bytePtr` takes each side of a choice of two constants, so byte i of such an
access is again a choice of two constants (or one constant), whatever `advance`
would have built. Every multi-byte reader and writer goes through `bytePtr`
(load, storeBytes, havoc, set, readBytes, writeBytes, the init tracking).

## Not done

`Terms::lift` on two operands could treat `ite(c, x, y)` and `ite(!c, y', x')`
as the same choice, which would keep `advance` itself from losing the choice.
The memory fix does not depend on it. `copyArray` and the symbolic-length copy
read `advance(src, d)` with a symbolic `d` after `prepare(st, src)`; memcpy and
memset of a fixed and of a nondet length (at most 4) through the same choice
pointer gave the right verdict on seven safe and unsafe variants, but those
paths were not read through for the same gap.
