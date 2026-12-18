# Prove zero-initialized pthread handle admission

The cafe_ccic globals `ldv_thread_2` through `ldv_thread_5` are tentative definitions and start at zero. Main, with a temporary print added, run on cafe_ccic.ko.cil-2 with unreach-call and ILP32, refused `ldv_thread_5 = global i32 0`. Its address term was the constant `0x0000000c00000000`: object 12, offset 0. Its loaded term was not constant. It was a concatenation of four byte-array selects at offsets 3, 2, 1 and 0 over an initial-memory expression containing 1,304 stores. That expression includes four zero stores at this global's address.

`Terms::select` limits its local constant-index store search to 256 steps. The handle's zero stores are below that search limit, so the four reads remain terms instead of folding to zero. Thus the reason here is unfurled initial-memory byte reads, not a symbolic address, a non-zero initializer, or deferred layout. The insmod registration wrapper creates into `ldv_thread_5`; its deregistration wrapper loads it, joins it, and assumes the join returned zero.

The initializer audit retains its syntactic fast path. If equality with zero does not fold to true, it adds the negated equality to `handleInvalid`. The existing `rejectInvalid` path proves that obligation UNSAT after SC constraints have been added; failure to prove it rejects the threaded encoding with `invalid pthread handle storage`. The obligation is unguarded, as permitted: this is conservative for loads whose execution is conditional.

Initial memory is unchanged. `resolveThreadMemory` is still called once, at the same point. Runtime numeric writes, numeric handle observations, partial overwrites and the provenance audits behave as on main. A real non-zero initializer remains unsupported, including when a later create would overwrite the cell.

The ten YAML property pairs were rerun with `-m32 --incremental-bmc --k-induction`, a 120 s limit and an 8 GiB address-space limit. The verifier reports that threads use bounded SC exploration without induction. Later stopping points were recorded without extending the implementation to other refusals.

| Task | Property | Result | Stopping point | Seconds |
|---|---|---|---|---:|
| cafe_ccic-v4l2-uninit.ko.cil-1 | valid-memsafety | 120 s timeout; no verdict | Walking main at bound 1 | 120.00 |
| cafe_ccic-v4l2-uninit.ko.cil-2 | valid-memsafety | 120 s timeout; no verdict | Walking main at bound 1 | 120.00 |
| cafe_ccic.ko.cil-1 | unreach-call | out of memory under 8 GiB cap (exit 6); no verdict | Walking main at bound 1 | 85.41 |
| cafe_ccic.ko.cil-1 | valid-memsafety | 120 s timeout; no verdict | Walking main at bound 1 | 120.01 |
| cafe_ccic.ko.cil-1 | no-overflow | out of memory under 8 GiB cap (exit 6); no verdict | Walking main at bound 1 | 85.43 |
| cafe_ccic.ko.cil-1 | no-data-race | 120 s timeout; no verdict | Walking main at bound 1 | 120.00 |
| cafe_ccic.ko.cil-2 | unreach-call | out of memory under 8 GiB cap (exit 6); no verdict | Walking main at bound 1 | 70.25 |
| cafe_ccic.ko.cil-2 | valid-memsafety | 120 s timeout; no verdict | Walking main at bound 1 | 120.01 |
| cafe_ccic.ko.cil-2 | no-overflow | out of memory under 8 GiB cap (exit 6); no verdict | Walking main at bound 1 | 69.73 |
| cafe_ccic.ko.cil-2 | no-data-race | out of memory under 8 GiB cap (exit 6); no verdict | Walking main at bound 1 | 117.69 |

The selected zero-cell tests cover both tentative and explicit zero definitions, safe workers and reach_error workers, at both widths. They already pass on main, where these small programs fold to zero, and guard the outcome. Non-zero tests check the new admission diagnostic. Earlier tests expecting non-zero initializers to act as no-thread values were replaced.

Native ASan+UBSan builds (LP64) agree: safe tests exit 0, false twins reach reach_error, and the non-zero tests run without their invalid join, which POSIX leaves undefined. The thread, pthread, handle, join and detach tests pass (360).

Follow-up issues: none
