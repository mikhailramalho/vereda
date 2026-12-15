# No-object mark on computed integer addresses (#1836)

After #1823 a pointer made from a literal address past the first page that
names no object was reported when dereferenced, but three shapes lost the
mark and answered TRUE under valid-memsafety: arithmetic on the converted
pointer before a store (`(take ? (int *)0xA000 : a) + 1`), a pointer copied
byte by byte, and a choice of two integer constants cast to a pointer
(TRUE at -m32). All three fault natively under ASan.

The mark was decided from the term's shape: a constant integer, or a
constant offset in object 0. It is now decided from the decoding itself.
`fromAddress` marks every nonnull address whose decoding lands in object 0,
whatever the integer's form. `advance` and `mask` carry the mark from their
operand to the result once any such address exists. A load of integer
bytes as a pointer decodes them against the objects present, as an inttoptr
does, so a byte-wise copy keeps the mark; environment and runtime bytes
keep their open-world meaning.

Decoding every integer load unconditionally made solving 6-10% slower on
hash_fun.i (`--unwind 5`, -m32) and memtrack_list_linked, which have no such
addresses: pointers made from a failed allocation (`&p->l` with `p` null)
are stored as integer bytes. The load decoding now runs only once an
address that names no object exists; with that the two tasks time as main.
The gap left: integer bytes that never passed through an inttoptr (an
integer memcpy'd into a pointer) before any such address exists are still
taken as open world.

A write through a nondet integer address at or above the first page is now
an invalid dereference, as natively it is; `mem_lazy_layout_fromaddress`
turns the pointer check off to keep testing only its aliasing claim.

Follow-up issues: none
