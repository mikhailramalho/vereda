# Lifetime of allocations in loops without releases

An arbitrary pointer's history tag may name any generation from one
allocation site. A dead flag copied from one allocation would make an
unsound assumption about the others. This step instead uses a lifetime
invariant that follows from the effects of the loop and its callees.

Every successful heap allocation starts live. When the transition cannot
release memory, repeated transitions preserve that fact for all allocations
they introduce. Require the selected loop's allocation sites to account for
all historical tags in order, with no historical stack sites, no opaque
effects, no releases and no nested invocation. Only apply the argument at
instructions in that loop. An older concrete object may still be dead.
The usual freed check remains on that arm.

For a constant displacement from a choice of null or allocations made in
this loop, the SSA origins can also exclude garbage and establish the
extent. Only use this stronger fact when every intermediate choice and
allocation is local to the loop. Null checks remain in place. Historical
integer loads still get independent values. A load or store without proven
extent remains a separate observation.

## Validation

In the regression, an iteration writes the last byte of the previous
iteration's four-byte allocation. The size-only build stopped at the
dereference. This build proves it at k=1 on both ILP32 and LP64. A
noinline helper that frees each new allocation prevents the certificate.
The step refuses the dereference and the base reports FALSE_DEREF.
Native ASan at both widths, with four iterations and leak checks disabled,
reached the explicit abort in the safe case and diagnosed heap-use-after-free
in the twin. The 315 focused CTest runs and four additional twin runs passed.

I used the same 296 inputs, 60 s per task, two CPUs, 16 GiB address space
and incremental k-induction wrapper as in the extent survey. The 148
previously solved controls retained identical results on 34e6b7644,
0f2117ee0 and this build. Each returned 66 TRUE, 67 FALSE_MEMTRACK,
9 FALSE_DEREF and 4 FALSE_FREE. The same two cases timed out in all
three runs. The sums of wall seconds were 402, 398 and 385 respectively.
No wrong verdicts occurred.

All 148 previously unresolved TRUE cases timed out on both the size-only
and lifetime builds. On 21 cases the first refusal moved beyond the
dereference. Nineteen Broom cases next need a pointer store and two other
tasks need a load. On the remaining 127 cases the first observation was
unchanged. The final attempted bound was the same in 119 cases, deeper in
14 and shallower in 15. These single runs show no consistent depth gain.
The 296-task measurement used the extent branch before its merge. The
regression suite was repeated after applying the lifetime change to
02647e069. All 333 focused checks passed on that base.

In sll-lst-data, the new tail is stored in the old tail's next field and
then reloaded from that field. In Forester sll-01-1 the effect and history
requirements still leave the dereference uncovered. The proof here cannot
justify treating a reachable pointer as live in a loop that frees nodes.
It also says nothing about the reachability of every earlier generation at
program exit. The cleanup policy remains unchanged.

## First observations that changed

The last two columns give the last attempted bounds on the two builds.

| Task | Size only | Lifetime | Before | After |
|---|---|---|---:|---:|
| `list-ext-properties/test-0513_1.yml` | `__vereda_check_deref` | `load` | 7 | 7 |
| `memsafety/test-0513.yml` | `__vereda_check_deref` | `load` | 5 | 5 |
| `memsafety-broom/dll-backwards.yml` | `__vereda_check_deref` | `store` | 7 | 7 |
| `memsafety-broom/dll-fst-data.yml` | `__vereda_check_deref` | `store` | 11 | 11 |
| `memsafety-broom/dll-fst-shared.yml` | `__vereda_check_deref` | `store` | 13 | 13 |
| `memsafety-broom/dll-lst-data.yml` | `__vereda_check_deref` | `store` | 11 | 11 |
| `memsafety-broom/dll-lst-shared.yml` | `__vereda_check_deref` | `store` | 13 | 13 |
| `memsafety-broom/dll-middle-data.yml` | `__vereda_check_deref` | `store` | 11 | 11 |
| `memsafety-broom/dll-middle-shared.yml` | `__vereda_check_deref` | `store` | 13 | 13 |
| `memsafety-broom/dll.yml` | `__vereda_check_deref` | `store` | 15 | 13 |
| `memsafety-broom/sll-fst-data.yml` | `__vereda_check_deref` | `store` | 11 | 11 |
| `memsafety-broom/sll-fst-shared.yml` | `__vereda_check_deref` | `store` | 9 | 11 |
| `memsafety-broom/sll-lst-data.yml` | `__vereda_check_deref` | `store` | 11 | 11 |
| `memsafety-broom/sll-lst-shared.yml` | `__vereda_check_deref` | `store` | 9 | 11 |
| `memsafety-broom/sll-middle-data.yml` | `__vereda_check_deref` | `store` | 11 | 11 |
| `memsafety-broom/sll-middle-shared.yml` | `__vereda_check_deref` | `store` | 9 | 9 |
| `memsafety-broom/sll-shared-after.yml` | `__vereda_check_deref` | `store` | 9 | 9 |
| `memsafety-broom/sll-shared-before.yml` | `__vereda_check_deref` | `store` | 13 | 13 |
| `memsafety-broom/sll-shared-sll-after.yml` | `__vereda_check_deref` | `store` | 7 | 7 |
| `memsafety-broom/sll-shared-sll-before.yml` | `__vereda_check_deref` | `store` | 9 | 9 |
| `memsafety-broom/sll.yml` | `__vereda_check_deref` | `store` | 15 | 13 |

Follow-up issues: none
