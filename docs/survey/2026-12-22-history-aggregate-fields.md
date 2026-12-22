# Forward historical pointers through packed SSA records

The cir2c allocator returns a pair of pointer and count. In the
unreach-call induction step a pointer can name any older allocation at
one site. The generic check treated a pointer-containing aggregate as
an unsupported observation even while inserting a pointer into poison.

Insertion and extraction already project fields in the encoder. Its
packedWidth uses the entire pointer sort, which includes object tag and
offset. The field offset is the sum of the preceding packed widths at
each level. replaceBits changes just the inserted slice and fromField
preserves a projected pointer, with a separate Boolean conversion for i1.
Returning the packed term also preserves these slices. The step now
checks that all leaves are integers or ordinary pointers before admitting
these transfers. Arrays, vectors and address-space pointers stay outside
this rule.

When the program actually compares or dereferences a projected pointer,
the existing scalar historical checks apply. Points-to analysis treats
an extracted pointer as unknown, so it cannot rule out its history row.
Aggregate arguments to calls, by-value copies, aggregate loop header
havoc and other properties keep their previous checks.

The twins use clang's swiftcall to return a record of two pointers and
a byte in registers at both widths. The safe case writes a projected
integer through the second pointer. The negative case needs two older
objects at the same allocation site to remain distinguishable. A separate
IR control passes the nested record by value and must stop at the call.

## Paired measurements

Both versions use c3b8c0bd3 with the unreach-call property through
vereda-wrapper.py, incremental BMC and k-induction. Each task had the
architecture in its YAML, two CPUs, query tracing and a 60 s wall limit.
Four ran at once. The last bound includes base checks between step
retries. A historical coverage query can itself time out before a refusal.

| Task | Wall s, main → patch | Last k, main → patch | Coverage, main → patch | Final query or verdict |
| --- | ---: | ---: | --- | --- |
| algorithm33 | 60.19 → 60.27 | 1 → 1 | insertvalue (refused) → none | step #4 |
| vector23 | 60.19 → 60.38 | 1 → 1 | insertvalue (refused) → none | step #4 |
| vector25 | 60.17 → 60.37 | 1 → 1 | insertvalue (refused) → none | step #4 |
| sym53c500_cs | 60.27 → 60.38 | 3 → 3 | call (refused) → call (refused) | step #1 |
| smc91c92_cs | 60.28 → 60.17 | 1 → 1 | call → call | step #1 |
| serio_raw | 60.17 → 60.19 | 1 → 3 | extractvalue → none | base #1 |
| w6692 | 60.17 → 60.17 | 1 → 1 | call → call | step #1 |
| ppp_generic | 60.17 → 60.18 | 1 → 1 | call → call | step #1 |
| poseidon A | 60.17 → 60.18 | 3 → 3 | call (refused) → call (refused) | base #5 |
| poseidon B | 60.17 → 60.17 | 3 → 3 | call (refused) → call (refused) | base #7 |
| atl2 | 60.16 → 60.19 | 1 → 1 | call → call | step #1 |
| isicom | 60.16 → 60.16 | 1 → 1 | call → call (refused) | step #1 |
| algorithm92 | 60.17 → 60.27 | 1 → 1 | insertvalue → none | step #4 |
| vector6 | 60.17 → 60.16 | 1 → 1 | insertvalue (refused) → none | step #4 |
| it87_wdt | 1.80 → 1.50 | 3 → 3 | call (refused) → call (refused) | FALSE_REACH |
| pc87413_wdt | 3.71 → 3.40 | 5 → 5 | call (refused) → call (refused) | FALSE_REACH |

The last four rows are the previously solved list. Poseidon A is
4a349aa-1 and B is 4a349aa. Both versions gave the correct FALSE_REACH
on the two watchdog tests, fourteen timeouts and no wrong verdict.
The two historically solved cir2c controls already time out on main.

All five cir2c programs got past the allocator pair. At the time limit,
algorithm33, vector23, vector25 and algorithm92 were checking an unwinding
assertion in strlen. Vector6 was checking an unwinding assertion in the
translated program. serio_raw reached base bound 3 after exhausting the
existing induction storage budget. Walking farther costs memory. Peak RSS
rose from 0.85 to 2.48 GiB on vector25 and from 0.88 to 2.61 GiB on
serio_raw.

At both 32 and 64 bits the safe twin moved from UNKNOWN to a proof at
k = 1. The negative twin retained FALSE_REACH. The nested aggregate
control remained UNKNOWN at k = 1 with a refusal at the by-value call.
All 203 selected heap, history and aggregate regressions passed in 20.42 s.

Follow-up issues: none.
