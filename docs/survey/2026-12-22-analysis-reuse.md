# Avoid repeated analysis of the same IR and proof states

## Measurements

I built 99704ec3d and the changed sources with the same LLVM 23 Release
configuration. All 26 paired runs agreed on exit code and verdict. The
controls included both outcomes for state closure, affine hulls, octagons,
callee recurrences, thread invariants and race checks. I used the first
two RUN lines where available. For example, affine_hull_scalar_safe took
2.757 and 2.801 seconds at 64 bits. These controls show no general
end-to-end speedup for small loops dominated by solving.

Here are median verifier seconds and process peak RSS in KiB over three
runs. The two C runs use kinduction_shared_offsets with the checked-in
flags. Twenty conditional additions give 1,048,576 paths but just 21
distinct offsets. Both versions prove the same remainder at bound one.

| Case | Main seconds | Changed seconds | Main KiB | Changed KiB |
| --- | ---: | ---: | ---: | ---: |
| Conditional additions, -m32 | 0.179 | 0.036 | 83048 | 46508 |
| Conditional additions, -m64 | 0.181 | 0.037 | 83752 | 45744 |
| 1,000 shared loads | 0.014 | 0.012 | 35552 | 36028 |
| 10,000 shared loads | 0.213 | 0.039 | 39668 | 39624 |
| 30,000 shared loads | 1.680 | 0.101 | 47700 | 47688 |

The last three rows run generated 64-bit LLVM IR directly with
`--property no-data-race`. Main stores 1 to a zero-initialized i32
global and branches to a block that creates a single worker with a
stack thread handle. The worker performs N straight-line volatile loads
of that global and returns null. Both versions prove TRUE statically.

To isolate the passes I also timed repeated public analysis calls on
one parsed module, excluding parsing and solving. The table gives median
process CPU milliseconds per batch of calls over three runs. Candidate
counts or Boolean results matched. The last four rows use Clang IR at
-O0 with optnone disabled followed by mem2reg. The small timing changes
on those fixtures should be treated as controls.

| Analysis and input | Calls | Main ms | Changed ms |
| --- | ---: | ---: | ---: |
| Recurrences, 19 selects between x and x+2 | 1 | 65.67 | 0.53 |
| Recurrences, 2,000 calls adding 2 through alternating global pointers | 100 | 246.17 | 60.08 |
| State closure, 1,000 inputs then their sum, two globals | 5 | 57.71 | 26.81 |
| Static race, 10,000 reads | 5 | 861.46 | 9.66 |
| Local address, 14 additions of an index guarded below 16 into 256 bytes | 20000 | 117.81 | 55.61 |
| Thread invariant, sc_invariant_interval | 500 | 246.60 | 235.93 |
| Affine, affine_hull_scalar_safe | 500 | 25.56 | 22.43 |
| Octagons, kinduction_octagon_sum_safe, uint32_t | 500 | 129.42 | 128.52 |
| State closure, kinduction_state_closure_safe | 1000 | 25.10 | 24.66 |

Peak RSS for the 1,000-input closure probe fell from 53928 to 29364
KiB. This synthetic case measures projection setup and returns false
from the proof attempt in both versions.

## Scope and checks

- Function analyses live for one recurrence search with immutable IR
  and one points-to graph. Cache complete callee summaries by function
  and pointer bindings, including byte offsets. Keep the active call
  guard and exclude all results that encountered recursion. Reapply
  actual trip arguments and caller execution counts to copies.
- Compute offsets relative to a single header phi. Constants and
  offsets have different acceptance rules and separate memo tables.
  Reject cycles outside the header. Modular translation preserves
  distinctness, so a constant step cannot have a child with two choices.
  Remainders still use every distinct offset. The number of distinct
  offsets itself can be exponential.
- Flat affine rows keep nonzero columns in order. Elimination still
  scales by the pivot and divides by the row gcd. Skip empty erases
  because moving the tail onto itself invalidates LLVM APInt values.
  In octagon narrowing, unrelated variables have only the independent
  product with the updated dimension. Retain both signs for related
  dimensions.
- Live-out facts propagate to predecessors until no block gains an
  input. Include every incoming phi operand and comparison operands
  read by edge refinement. At projections after phi transfer, require
  a preceding local definition and a remaining use or live-out fact.
  Address recursion shares dominance only within a single SSA query.
- A queued control always reads the latest joined facts. Clear the
  flag before stepping so self-loops can schedule another visit.
  Finite observation partitions remain specific to race proofs.
  Skipping redundant visits can change budget consumption and the
  order in which widening sees arrivals. Refusal still falls back.
- A spawn can reach an earlier instruction in the same block only
  on a cycle. Cache exact successor closures lazily per spawn block.
  Check every pair containing a write including a repeated worker's
  own write. Read-only pairs cannot conflict. The new tests place
  a write before, after and before a cyclic spawn. Join dominance,
  mutex checks and dynamic race reporting keep their existing rules.

Follow-up issues: none.
