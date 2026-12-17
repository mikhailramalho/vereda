# Separating writes from ranking memory cells (#1857)

The previous module audit rejected any store outside a fixed object with
a constant, in-bounds offset. This lost all memory signs when an unrelated
array index was symbolic or a helper reloaded a heap pointer before writing
through it.

## Object identity

Vereda's GEP encoding advances a pointer by changing its offset. Even a
wrapping offset leaves the object ID unchanged, as does advancing through
the bytes of a store. Walk all store destinations back through GEPs, phis
and selects, requiring every producer to have known provenance. Global
and stack objects, null and the modeled malloc and calloc results suffice.
Free changes liveness without writing cell bytes. The proof uses neither
inbounds promises nor an assumption that invalid accesses terminate.

The separate use audit still rejects an integer cell if its address
escapes through any such merge, pointer store, or nonzero or variable
offset. Thus a derived write rooted at the cell can only be a full store
already included in the sign equations. A derived write rooted at any
other object cannot reach the cell.

## Reloads

A simple pointer reload needs an isolated pointer slot. Audit every use
for direct full pointer loads and stores. Check the global initializer or
require an entry store before the local reload. Allow stored whole object
pointers or null, including a nullable allocation result. Spilling an
offset from null can instead produce an integer address, so the audit
declines derived values at the spill boundary.

These checks hold simultaneously by induction over writes. Before a
first unexpected write, every reloaded pointer has an audited source.
No source can designate the slot or integer cell indirectly because
both use audits reject address escapes. A direct store is included by
construction. An integer-derived destination, partial slot update, opaque
call or other unaudited writer still disables memory signs. The Andersen
hints alone cannot justify excluding a possible writer.

## Measurements

Compared Release binaries from 1ae21e21d and this change on every run
of the ranking memory tests at 32 and 64 bits. All six new
positive configurations changed from UNKNOWN to SUCCESSFUL. They cover
a global array, direct malloc and malloc reloaded through a global slot,
each written at a symbolic index. The prepared 64-bit IR for the reload
case contains the store to the slot, pointer load and indexed store.

The other 26 verdicts stayed unchanged, with 16 FAILED, six SUCCESSFUL
and four UNKNOWN. The negative tests include a pointer slot that may
receive the cell address, a choice of destinations including the cell,
and a forged pointer written through directly or after reloading.
CTest selected 1,098 ranking and termination cases, with 1,018 passing,
80 skipped and no failures.

Follow-up issues: none
