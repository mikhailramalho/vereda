# One read for tables of known bytes

`Memory::load` had three paths for a read at a bounded unknown offset into one
object. The first read the known bytes only, for at most 16 entries or 1024
bytes, and folded equal numbers or chose between pointers. The second put known
bytes over the object's arrays for integers of at most 8 bytes. The third did
the same for pointers, but gave up on an entry that is an integer and on a
domain with fewer stored bytes than entries.

`Memory::readTable` replaces the three. It looks every byte up in the known
bytes, then in the constant-index stores and the fill of the arrays, for every
type. Where the entries outnumber the stored bytes, it visits only the entries
a stored byte touches; the others are the fill. The stored bytes thus bound the
work, and the limits of 16 entries and 1024 bytes are gone. Pointers that name
an object are rebuilt before the choice, as before. Integers in pointer slots
have no object base to keep, so those of one provenance are joined first and
decoded once. A byte with no known value, or an entry whose bytes differ in
provenance, still falls back to the arrays.

Numbers that differ are still read from the arrays, except while a loop summary
asks for the ranges of the entries.

The two paths that split a pointer that is a choice of addresses stay: they
join reads of different objects, which have no common offset range.

| program | before | after |
|---|---|---|
| 3 pointers in a table of 4096, safe | 1.86 G instructions | 0.41 G |
| 256 pointers and small integers, safe | no answer in 60 s of CPU time | 0.4 s |

On 40 sv-benchmarks tasks that reach the old paths, with 60 s of CPU time each,
all verdicts are the same: 16 answered before and after. User instructions of
the answered tasks above 1 G stay within 8%.

The size limits in `table.cpp`, which fits a formula to a written table, are
unchanged. Choosing by size there needs a cost for a multiplication and a
remainder against a choice, which nothing in the code gives yet.

Follow-up issues: none
