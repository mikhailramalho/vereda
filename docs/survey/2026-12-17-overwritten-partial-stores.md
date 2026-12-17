# Overwritten stores in termination proofs (#1879)

Clang puts the first full store of termination_private_cell_assume_safe
in the loop header. A nondeterministic byte store in the entry block
previously excluded the object from fixed-cell promotion.

Loads and variable accesses still agree on one aligned integer width.
Group fixed stores by the cell containing their entire byte range.
Reject a straddling store. Keep partial writes in the original memory
of the proof copy and promote only full accesses when a full store
dominates all loads but dominates no partial write of the same cell.

For each reachable partial write there is then an entry path to it
avoiding that full store. If any continuation reached a load without
crossing the full store, concatenating those paths would contradict
dominance of the load. This argument works across backedges as well.
Existing lifetime and variable alias checks still apply.

## Measurements

Release build against 1ae21e21d, LLVM 23, termination at unwind 1.
Times and peak memory are single verifier readings.

| Target | Base | With promotion |
| --- | --- | --- |
| -m32 | UNKNOWN, 17 ms, 41 MB | TRUE, 9 ms, 33 MB |
| -m64 | UNKNOWN, 16 ms, 41 MB | TRUE, 9 ms, 32 MB |

The interior byte reset in termination_private_cell_interior_false
keeps the loop running on both targets. Both versions return UNKNOWN.

Follow-up issues: none
