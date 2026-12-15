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

Integer bytes loaded as a pointer, such as a memcpy of an integer into a
pointer or a union's integer member read through its pointer member, decode
against the objects present at every load, whatever came before. The result
marks only the loaded pointer's dereference check, not the stored-mark map:
stored again, the bytes stay an integer's and decode again at the next load.
A first version fed it into that map and gated it on an earlier no-object
address; feeding the map made the stored provenance symbolic and solving
6-25% slower on hash_fun.i (`--unwind 5`, -m32) and memtrack_list_linked,
and the gate missed bytes loaded before any inttoptr. Now both time as main.

A write through a nondet integer address at or above the first page is now
an invalid dereference, as natively it is: `mem_lazy_layout_fromaddress_deref`
expects it, and `mem_lazy_layout_fromaddress` turns the pointer check off to
keep testing only its aliasing claim.

Follow-up issues: none
