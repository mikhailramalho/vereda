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

- a ptrtoint whose integer does more than offsets and masks, a same-object
  difference or compare, a compare with a constant below the first page,
  passing to a defined function that uses it so, to a C library model, to an
  external Vereda knows nothing of (its result is unconstrained whatever it
  gets) or to a call the walk ends at (a Rust panic or exit), a store into a
  local never read, or a round trip back to a pointer; two addresses
  compared for equality count as the two pointers would (CIL writes every
  pointer compare that way);
- an ordered compare with a pointer that may be into another object, unless
  the counted relation check prunes it (as before), or a constant pointer
  below the first page (the Linux driver harnesses' error pointers);
- an equality compare with another identified object, or, where the module
  makes up addresses (an inttoptr of an integer not rebuilt from pointers up
  to constant offsets and tagged low bits, integer bytes read as a pointer,
  or a pointer an unknown external or a nondet call returns), with any
  pointer;
- inline assembly.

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
list program observed; the last is how the Linux driver harnesses test for
error pointers.

## Layout and recovery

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

One probe got slower: `u_ord66` at -m64 (66 observed globals, four ordered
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
`05_pfscan` and `04_bzip2smp` are back at main's time and memory, and
`kinduction_heap_format_delayed` is within half a second. Five stay slower,
each for an observation the predicate cannot rule out statically:

| test | main | this change | why |
|---|---|---|---|
| mem_roundtrip_table_fail | 1.9 s, 93 MB | 8.4 s, 196 MB | `p - &g0` with p loaded from a table |
| mem_roundtrip_table_safe | 2.9 s, 94 MB | 10.9 s, 203 MB | the same |
| 23_picosat | 1.8 s, 104 MB | 7.0 s, 404 MB | a tagged pointer's address used as an index |
| rust_string_vec_zeroed_assert | 0.9 s, 63 MB | 2.7 s, 294 MB | `copy_nonoverlapping`'s precondition orders a loaded pointer |
| rust_vec_push_i32 | 2.1 s, 129 MB | 5.6 s, 489 MB | a `Result` read through integer bytes stored by an out-parameter |

The 151 tasks the sequential k-induction BenchExec run of #2228 lost, at 60 s
each: this change solves 70; main solves 34 more of them at that limit, and
neither solves the other 47 (they need longer). Most of the 34 are Linux
drivers and C++ vectors that subtract two pointers loaded from a structure
(`skb_headroom`, a vector's `end - begin`), where C makes a difference between
two objects undefined but the predicate does not assume that; the rest
compare loaded pointers with function addresses where the module makes up
addresses, or order the arguments of a hand-written `memcpy`. None gives a
wrong verdict.

Follow-up issues: none
