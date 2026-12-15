# Intel TDX FALSE losses: frame probes and witness replay

Issue #1895: Intel TDX tasks that gave FALSE before #1807 time out after
it. The four samples are the `expected__cover_exit_havoc_object` tasks of
`tdh_sys_init`, `tdh_sys_update`, `tdh_sys_config` and `tdh_sys_shutdown`,
run with the flags of `contrib/benchexec/vereda.xml` (incremental BMC,
k-induction, 60 s, LP64, unreach-call).

## Cause and bisect

Bisecting on `tdh_sys_init__expected__cover_exit_havoc_object` gives
94d92ddf7 (#1807, "Prove array iterations independent before summarizing
loop effects") as the first bad commit. Its parent gives FALSE at bound
65535 in 17 s; #1807 finds the violation at bound 2303 and then times out
writing the witness. Init and update both lose their FALSE this way.
Config does not change verdict across #1807, so it gives no evidence of a
second regressing commit.

## Why the walk costs more

#1807 broadens the array-summary candidates and proves their frame by
walking one symbolic iteration (`Walk::provesFrame`), then checking that
every store hits the proposed cell. The TDMR initialisers write several
distinct fields per iteration, and the inner reserved-area loop writes both
`offset` and `size`. Such a loop can never meet the one-cell frame, yet each
call walked a trial iteration, failed, and then walked the initialisation
again by ordinary unrolling. Instrumentation counted 67 failed attempts in
`__VERIFIER_nondet_array_1D_struct_tdmr_info_entry_s`, 12.5 s in all.

## Why the witness costs more

`init_handoff_data_region` fills `(num_handoff_pages + 1) * 4096` bytes,
each from a nondet call, with a nondet page count. Before #1807 the loop was
unrolled, which limited the region a given bound could reach. #1807
summarises it with an array of per-iteration choices, so the model is free
to pick a much larger region at an earlier bound: 1,695,744 bytes at bound
4095, against 61,440 bytes at bound 65535 before.

The witness writer then expanded every iteration of the summary through the
model's trip count, substituting the index into each trace step and
evaluating it. One compact formula became millions of evaluations and
waypoints: init's witness had 93,092 waypoints in 37.6 MB. Without a
witness the same run gave FALSE in 18 s.

## The fix

A witness must still pin every nondet value the violation depends on. A
validator binds each `function_return` waypoint to the next call at its
line, so pinning the value of iteration `i` needs waypoints for iterations
`0..i-1` too. The writer now replays a summary only up to the last
iteration it needs: the highest index at which the formula reads the
summary's choice array (collected before the writer adds reads of its
own), or the iteration of a violated check inside the loop. When the loop's
call site is called again before the violation, it replays all trips, since
the later call's waypoint needs the earlier ones. A summary whose choices
nothing reads gets no waypoints and costs no per-iteration work.

Writing only the entry iteration, as a first version of the fix did, is not
enough: strict replay (each nondet call takes the next return waypoint at
its line, else 0) then reached the error for 4 of 12 small programs. Main
and this fix reach it for all 12.

Frame admission now refuses, before any trial walk, a loop whose block
stores to two provably different cells when that block dominates the latch
and so runs on every iteration. A conditional block, such as a two-store
block under an `if (dbg)` that never runs, still goes to the trial walk,
which can admit the loop.

## Results

With the BenchExec flags and a 60 s limit:

| Task | Main | This change |
| --- | --- | --- |
| `tdh_sys_init__expected__cover_exit_havoc_object` | TIMEOUT | FALSE in 53.0 s, witness 11.9 MB |
| `tdh_sys_update__invalid_state_handoff_data__cover_exit_havoc_object` | TIMEOUT | TIMEOUT |

Init's final walk drops from 20.4 s to 1.1 s, and writing its witness takes
about 2 s. Its witness has 29,266 return waypoints against main's 93,067
(37.6 MB, from a main without the newer k-induction steps, which gave FALSE
in 26.8 s): the 1.7 MB handoff region gets none, as the violation reads
none of its bytes. Most of the rest pin the byte arrays filled through the
shared `__VERIFIER_nondet_array_1D_unsigned_char` helper, whose later calls
need the earlier ones. Most of init's remaining time, and all of update's,
goes to the inductive steps (44 s over 142 steps on init), which main
spends as well; update does not get past bound 255 on either.

On 12 small programs that pin values before, inside and after summarised
loops, at a reused call site, in two loops, and behind a nondet trip count,
strict replay of the new witnesses reaches the error for all 12, and ESBMC's
witness validator confirms all 12 (it rejects a witness with one value
changed).

The review programs (`witness_review_*.c`), the summary witness tests and
`witness_int64_min.c` are replayed natively under ASan and UBSan by
`summary_sparse_witness.py`, and all reach the error.
`summary_f11_dead_block` and its false twin are summarised again.

Config and shutdown still time out in their ordinary walk, after the
initialisers: shutdown in the scan of local-processor busy flags, config in
`input_rcx_is_valid`'s TDMR checks.

Follow-up issues: #1913.
