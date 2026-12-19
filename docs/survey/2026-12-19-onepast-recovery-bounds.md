# Bounds of a pointer recovered one past its object (#2259)

A pointer converted from an integer that is one past an object decodes to
that object at offset size, as it should: placement keeps a gap after every
object, so no other object starts there. A write through it still passed.
The bounds check skipped every object that integer recovery selects, on the
grounds that recovery only picks an object whose range holds the address,
but that range includes one past. ASan flags the write as a
global-buffer-overflow.

The bounds check now also covers the objects of a pointer that an inttoptr
in the program produced (Memory::fromProgramAddress), so the write fails
with an array-bounds violation. A multi-byte access from such a pointer that runs
past the object's end fails the same way. The base-plus-offset shortcut and
the early exit on an entailed match already gave an ordinary pointer, which
the check covered: `*(char *)((uintptr_t)a + 4)` failed before this change.

Every pointer load also carries an integer arm decoded the same way, for
bytes that hold no pointer provenance. Checking those objects for every load
made tests/esbmc-unix2/27_exStbFb.c.ll take 31 s instead of 2 s in an earlier
attempt, so loads keep the old behaviour. So do pointers from outside the
program, such as the result of a call without a body, which decode the same
way: a first version keyed on every decoded selector failed
tests/vereda/bounds_safe.c, where such a pointer may land one past the
program's heap array. A one-past address read back from memory as an integer
therefore stays unchecked, as does an outside pointer.

Regression tests at -m32 and -m64 rebuild an address from two 16-bit halves
pinned by assumptions: one past a four-byte array (FAILED, array bounds) and
its last byte (SUCCESSFUL). Native clang -O0 -fno-common runs of both exit
normally; under ASan and UBSan the first hits a global-buffer-overflow and
the second exits normally, at both widths.

Medians of three runs, one at a time, before and after (wall time):
tests/esbmc/32_floppy.c.ll 32.8 s and 33.1 s, tests/esbmc-unix2/27_exStbFb.c.ll
1.9 s and 1.9 s, esbmc-unix2/26_exStbKey 19.8 s and 20.2 s. Verdicts are
unchanged.

All tests matching bounds, layout, address, relation, pointer, malloc, zero,
opaque, extern, outside and havoc pass,
apart from esbmc-k-induction/is_pointer_invariant_list, a KNOWNBUG test that
times out.

Follow-up issues: none
