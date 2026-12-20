# Observed objects: free order and one-past adjacency only where seen (#2216, #2228, #2243)

Two changes made every object pay for a freedom few programs can see. Any
order of exposed objects (#2228) turned on for a whole module as soon as one
address was converted to an integer, and then laid out every exposed object
through the sorted runs. Letting one object's one-past address equal the next
base (#2243, C17 6.5.9p6) changed the chain itself and the integer-to-pointer
recovery ranking of every object. Both freedoms matter only for an object
whose address the program observes relative to another object, so they now
share one per-object predicate, `Walk::observed`, and every other object keeps
the gapped chain and the recovery terms main builds.

## The predicate

The walker decides it once per allocation site, statically, over the IR, and
passes it to `Memory::allocate` (`Memory::observing`, stored as
`Object::observed`). An object is observed when a pointer into it, followed
through casts, getelementptrs, phis, selects, defined calls and their
returns (as `exposed` follows it), reaches:

- a ptrtoint whose integer does more than offsets and masks, a C pointer
  subtraction (see the assumption below), a same-object integer difference
  or compare, a compare with a constant in the first page (or in the
  last, of the converted address itself),
  passing to a defined function that uses it so, to a C library model, to an
  external Vereda knows nothing of (its result is unconstrained whatever it
  gets) or to a call the walk ends at (a Rust panic or exit), a store into a
  local or global the program only loads and stores directly whose loads
  are used so, or a round trip back to a pointer; two addresses
  compared for equality count as the two pointers would (CIL writes every
  pointer compare that way);
- an ordered compare with a pointer that may be into another object, unless
  the counted relation check prunes it (as before), or a constant pointer
  in the first or last page (the Linux error pointers);
- an equality compare with another identified object, or, where the module
  makes up addresses (an inttoptr of an integer not rebuilt from pointers up
  to constant offsets and tagged low bits, integer bytes read as a pointer,
  or a pointer an unknown external or a nondet call returns), with any
  pointer;
- inline assembly.

A compare with a function's address observes nothing, for either object:
code and data addresses never meet, and a function's address can only equal
another function's or null. A constant address is the exception:
`f == (void (*)(void))0x1000` asks where f lies, and still counts
(`mem_base_0x1000_after_object` checks it). An integer difference from a
function's address is followed like any other arithmetic, since the address
can be added back (`layout_function_difference_fail`). The
`layout_function_compare_*` tests check that a compare with a function finds
no adjacency but leaves a data compare that does, and
`layout_error_pointer_safe` that no object or one-past address is an error
pointer. The same does
not hold for a global's address: one past a data object may be a global's
base (`a + 4 == b`, which a native build confirms), and that is exactly the
adjacency #2243 lets the program see, so compares with globals keep counting.

A pointer the per-object trackers cannot follow (loaded from memory, made from
an integer, returned by a bodyless call, a formal of an address-taken
function) has no object to blame. If the module observes such a pointer, or
reads pointer bytes as integers and uses them so, every object that escapes
is observed too, and so are the objects without an IR value of their own (a
thread's copy of a thread-local, a library buffer, a variadic area). Integer
bytes only copied to memory (a struct copied field by field) are not a use;
their destination is then checked like the source. A volatile access through
a pointer does not make its object escape, and the bodies of the C library
models are not scanned.

Not counted, so these keep main's answer: an equality compare between
pointers neither of which can be attributed to an allocation site, a
made-up address dereferenced without a compare, the text printf and its kin
make of an address, and compares with constants below the first page, where
only heap blocks of the low layout lie (two such compares on two blocks
could tell their order). Counting the first made every escaping object in a
list program observed; the last is how the older Linux driver harnesses test
for error pointers (`ptr > 2012`). The last page needs no such exception:
no object reaches into it (below).

The predicate assumes something Vereda does not check: a C pointer
subtraction (clang's `sub.ptr.sub` of two converted pointers) is a
difference within one object, as C17 6.5.6p9 makes the subtraction of
pointers into different objects undefined. Such a difference therefore
observes no layout, whatever the pointers. A program that subtracts pointers
into two objects gets the answer of the gapped chain rather than of every
layout. An integer difference of two converted addresses is defined and
still counts.

## Layout and recovery

No object, observed or not, reaches into the last page of the address
space, as none lies in the first: that page holds the error pointers
(Linux's `ERR_PTR`, `MAP_FAILED`), so a compare with a constant there has
one answer for every pointer into an object or one past it.

An object no layout can hold used to leave its paths without a model, so a
failure on them vanished: main answers SUCCESSFUL for a 32-bit global of
2^32 - 4000 bytes whose first byte an assertion reads, and the last-page
rule made `struct_fields_stride_summary_wrap32_false` (sized to end where
the first page begins on main) do the same. `Memory::allocate` now refuses,
as unknown, a constant-size object that needs more than the room between
the first and last pages, counting a gap byte, an end byte and its alignment,
and a static or stack object that, with those allocated before it (whether
or not they share a path), needs more. Heap objects count alone, since a
freed block's space may be reused (`github_775-1` allocates and frees 4 GiB
at 32 bits), and one that may not exist is left to the allocator, which
returns null. The refusal can be spurious near the bound
but no path goes vacuous through a constant size
(`layout_too_large_unknown`, `layout_too_large_pair_unknown`). The stride
test and its safe twin (whose SUCCESSFUL was as vacuous) now end 104 bytes
short of that room and still wrap to offset 8.

Until the first observed object is placed, layout is main's chain. From then
on observed objects take any disjoint order through the sorted runs of
#2228, and hidden objects keep their chain. A range now runs from its first
to its last occupied byte: an observed object spans its own bytes (an empty
one keeps one, so it has an address of its own), while a hidden one adds a
byte on each side, which keeps its one-past address and its base off every
other object. Two observed objects may therefore meet at one past; any other
pair stays apart by at least one byte.

Pointer equality compares addresses at a one-past/base boundary only when
both objects may be observed. Integer-to-pointer recovery follows
PNVI-ae-udi only for observed objects: one past an observed object, where
another observed object may start, recovers to that object whatever the ids
or the order deferred layout placed them in, and the base-plus-offset
shortcut and the early exit on an entailed match stop short of one past. For
hidden objects the recovery terms are main's. `fromAddress` no longer turns
free order on for the module: a conversion that observes nothing (a garbage
or loaded pointer decoded) leaves the chain alone.

## Verdicts

All 136 probes of both reviews (-m32 and -m64) keep the verdicts of the PR
that fixed them, except where putting the two freedoms together changes the
answer, and in each such case the new verdict is the one a native build
gives:

- an integer one past a global equal to the next global (`s_onepast`,
  `s_onepast_n`) is FAILED, where the order-only PR said SUCCESSFUL;
- the overlap probes whose bounds are inclusive (`u_ovl34`, `u_ovl40`,
  `u_ovl66`) ask whether two globals overlap or touch; they are FAILED (in
  2 to 53 s), where the order-only PR said SUCCESSFUL or timed out, and a
  plain -O0 native build reaches the error at both widths;
- a stack buffer whose one-past address may be a global's (`s_alloca`) is
  FAILED at once, where the order-only PR timed out;
- a heap block one past whose end a global starts (`r6`) is FAILED, as any
  order lets the block precede the global.

`layout_hidden_successor` asked whether a global may lie at the
second-highest address; no object reaches into the last page now, so it asks
for the highest base left, one page lower. One probe got slower: `u_ord66` at -m64 (66 observed globals, four ordered
compares) is FAILED in 30 s with the order-only PR and times out at 60 s
here, as the ranges now end at their last byte. The tests of both PRs carry
over. Four tests that asserted a gap now assert only disjointness:
`mem_early_slot_low_heap_safe`, `mem_base_0x1000_after_object` (its last
assertion), and #2243's three. `layout_onepast_deref_fail` keeps its pointer
in a register. With the pointer in a volatile local, as #2243 wrote it, the
compare is one of a pointer no allocation site explains, which is not
counted: the write under it is unreachable, as on main, where #2243 and a
plain native build reach it. `layout_onepast_deref_loaded_fail` keeps that
case as a known bug. Counting such compares would make every escaping object
observed wherever a list walk compares a loaded pointer with its head, the
cost this change removes. The unit tests mark their objects observed. A new
test, `layout_external_pointer_fail`, compares two pointers an unknown
external returns with two globals and then with each other.

## Cost

Wall time, median of three runs one at a time, main against this change:

| test | main | observed objects |
|---|---|---|
| esbmc/32_floppy | 40.4 s | 37.4 s |
| esbmc-unix2/27_exStbFb | 2.2 s | 5.6 s |
| esbmc/github_223 | 73.6 s | 78.9 s |
| esbmc-unix2/26_exStbKey | 26.4 s | 25.1 s |

32_floppy, github_223 and 26_exStbKey observe no object; their spread is the
solver's (github_223 took 66 to 102 s across runs). 27_exStbFb observes 7 of
73 objects: it compares the low 32 bits of a pointer that `mmap`, an unknown
external, returns with -1, which counts as observing an unattributed
pointer, so its escaping objects are observed.

The twelve tests #2228's bench flagged, one run each (wall, peak memory):
`rust_heap_assert`, `rust_heap_safe`, `mem_uintptr_choice_false`, both
`05_pfscan`, `04_bzip2smp`, `kinduction_heap_format_delayed` and both
`mem_roundtrip_table` tests (whose `p - &g0` the pointer-subtraction
assumption covers) are back at main's time and memory. Three stay slower,
each for an observation the predicate cannot rule out statically:

| test | main | this change | why |
|---|---|---|---|
| 23_picosat | 1.8 s, 104 MB | 6.5 s, 409 MB | a tagged pointer's address used as an index |
| rust_string_vec_zeroed_assert | 0.9 s, 63 MB | 2.5 s, 294 MB | `copy_nonoverlapping`'s precondition orders a loaded pointer |
| rust_vec_push_i32 | 2.1 s, 129 MB | 4.8 s, 490 MB | a `Result` read through integer bytes stored by an out-parameter |

The 151 tasks the sequential k-induction BenchExec run of #2228 lost, at 60 s
each: main solves 110 and this change 80, with no wrong verdict on either
side; the rest need longer than 60 s on both. Before the rules on function
addresses, the last page and slots only loaded and stored, this change
solved 81; the one task between the two runs (`pals_lcr.4` Problem12) took
56 s before and observes no object. The rules did not turn any of the 30
tasks main solves and this change does not: each of those observes objects
for more than one reason. Most are Linux drivers that compare pointers
with error constants outside both pages (the LDV models' `IS_ERR` tests
against `0x0ffffffffffff000` or `4294967295` on 64 bits), do arithmetic on
converted addresses (page frame numbers, `sub` of two converted addresses
outside a C pointer subtraction, addresses kept in integer fields or in
constant `pci_device_id` tables), or return an address-derived integer from
a callback whose address is taken. The others order the arguments of a
hand-written `memcpy` (aws-c-common), compare pointers in a C++ ordering
operator (cir2c-esbmc), or stop at a thread that receives a shared pointer
(`thread-join-binomial-race-3`, unknown at once).

The `2012 - ptr` of the driver harnesses' `ldv_ptr_err` is an integer
difference from a converted address, never turned back into a pointer, and
only stored, truncated and returned; the callers test it against zero. It
needs no observation as such: the slot rule follows it through the globals
the harness keeps error codes in, and a compare with a first-page constant
observes nothing. What still counts is the return out of a driver callback
whose address is taken. Following such a return through the direct calls
`lowerCalls` leaves (sound except for thread start routines, whose result
`pthread_join` reads) turned none of the 30 tasks at 60 s, since each also
observes for another reason above, so it was not kept.

Follow-up issues: #2275
