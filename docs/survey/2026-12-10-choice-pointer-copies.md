# Copies and fills through a choice of two constant pointers

Issue #1365, the question #1362 left open: `Memory::prepare` leaves an object's
known bytes out of the arrays when the pointer is a constant or a choice of two
constants (`Terms::split`). #1362 made `bytePtr` keep such a choice for every
byte of an access. `copyArray` and the copy of a symbolic length read
`advance(src, d)` with a symbolic `d`, not through `bytePtr`. Can any access in
`src/memory` that follows a `prepare` which skipped the flush read or write the
arrays where the known bytes should have been?

It cannot. No source change; sixteen regression tests pin the behaviour.

## The rule

A byte is read by `readByte` and written by `writeByte`. Both take each side of
a split, look a constant pointer up in the known bytes, and send anything else
to the arrays. So an access is right when either the pointer `prepare` saw is
the pointer of every byte, split or constant, or the objects it may hit were
flushed by hand before the arrays are read.

## The callers of prepare

`load`, `storeBytes`, `setBytes` and the byte loop of `havocWith` call
`prepare(st, p)` and then touch `p` and `bytePtr(p, i)`. When `p` is a split,
`bytePtr` gives `ite(c, x + i, y + i)` over constants: `Terms::ite` may return
the existing ite on the negated condition, which is still an ite of two
constants, so every byte is a split or a constant. When `p` is not a split,
`prepare` flushed.

`store` and `load` on an object of elements read or write its array directly
only when `element(p)` holds, which excludes constants and splits, so the
`prepare` before it flushed.

`copy` of a fixed length, and `set`, `havoc` and `copy` of a symbolic length
when the range write does not apply, call `prepare` on the raw pointer and then
`readBytes` and `writeBytes`, which first take `nonNull(p)`. For a split that
is the same split or one of its two constants. For anything else `prepare`
flushed every candidate of `p`, and those of `nonNull(p)` are among them. The
bytes then go through `bytePtr` as above.

`writeByte` on an array of fields with a stride that is no power of two calls
`prepare` on the mapped field pointer and reads and writes that same pointer.

The walker's `memcmp`, `memchr` and `strlen` call `load` on `advance(p, i)`,
one byte each: `prepare` and `readByte` see the same pointer, which is flushed
when `advance` did not return a split.

## The readers of advance(src, d)

`copyArray` flushes every candidate of `src` and flushes the destination object
(or drops its known bytes when the copy covers it) before it takes the
snapshot the lambda reads. It never relies on `prepare`. A destination that is
a split is copied a side at a time and joined by `ite`.

The copy of a symbolic length flushes every candidate of `src` before its
snapshot, and `writeRange` flushes every candidate of the destination before
it wraps their arrays. `set` and `havoc` of a symbolic length go through
`writeRange` too. `candidates` of a split returns the objects of both sides,
whatever shape `advance` gives the object afterwards.

`fillRange`, `havocRange` and `applyRange` work on one constant object and
flush it or erase the range written; `fillObject` and `fill` overwrite the
whole object and drop its known bytes.

`copyInitRange` and `initRange` are the same reads for the initialised bits.
`flushInitFor` has no exception for a split: a pointer that is not a constant
flushes its object, or every object when the object is not a constant.

## What was tried

28 programs in the shape of #1362's tests: a load through `c ? a : b`, then
memcpy, memmove, memset, memcmp, strlen or a struct assignment through
`p == a ? a + 1 : b`, with arrays of different sizes; fixed and nondet
lengths; 4-byte and 1024 to 2000-byte ranges (the latter take the lambda
paths); a loop cycling the pointer. Each ran with `-m64`, `-m32`,
`--unwind 2`, `3` and `4` and incremental BMC, and natively under clang ASan
and UBSan over a grid of nondet values. Of the 140 runs, 137 gave the verdict
the native result calls for. The unsafe loop needs two iterations and is
rightly SUCCESSFUL at `--unwind 2`; the safe loop is unbounded and gave no
verdict in the two runs without `--unwind`. Three more programs put the choice
inside an array of 12-byte structs (below), right in both data models.

To see that the programs reach the code in question, four mutations were
built behind a switch, one at a time: `bytePtr` without the split case, and
the flush removed from `copyArray`, from the symbolic copy's source and from
`writeRange`. Each gave wrong verdicts, both ways, on the programs meant for
it (16, 4, 8 and 10 of 54 runs each), so each flush is needed. The tests
added, and the mutation each fails under (`choice_copy_array_false` and
`choice_fields_*` fail under none and only pin today's verdict):

| test | guards |
| --- | --- |
| `choice_copy_from_safe`, `choice_copy_to_false`, `choice_copy_move_*`, `choice_copy_len_from_safe` | `bytePtr` under `readBytes` and `writeBytes` |
| `choice_copy_array_safe` | the flush in `copyArray` |
| `choice_copy_range_from_*`, `choice_copy_len_to_safe` | the source flush of the symbolic copy |
| `choice_copy_range_to_false`, `choice_copy_len_to_*`, `choice_fill_len_false`, `choice_fill_range_safe` | the flush in `writeRange` |
| `choice_fields_*` | a split inside an array of 12-byte structs kept per field |

## One place that leans on the walker

`readByte` on an array of fields with a stride that is no power of two builds
the field pointer from the offset and from its remainder by the stride. For a
split offset these are two ites, which could choose on opposite conditions as
in #1079, and the result would then read the field's arrays with no flush
(`writeByte` prepares the mapped pointer; `readByte` cannot, its state is
const). It does not happen: an object gets field storage only when every
pointer into it is a getelementptr whose variable part is a multiple of the
stride, with no phi, select or stored copy of the pointer
(`computeFieldLayout`), so both sides of a split have the same remainder,
`fieldRemainder` folds to a constant, and the mapped pointer is one ite over
constants. The remainders differ only when the index times the stride wraps
around the address space, which is undefined in C.

## Terms::lift on opposite conditions

Not done. Letting `lift` treat `ite(c, x, y)` and `ite(!c, y', x')` as one
choice would make `advance` keep a split by itself, which makes `bytePtr`'s
special case redundant and removes the reliance on the walker above. No wrong
verdict needs it today. It is still worth having as a simplification, and
because a pointer that stays a split skips a flush; it changes the terms of
every operation that lifts, so it wants its own change with a benchmark run.
