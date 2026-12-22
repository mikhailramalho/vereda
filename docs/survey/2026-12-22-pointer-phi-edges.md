# Excluding unused inputs to pointer PHIs

## Source of the cost

The #2311 comparison showed a slowdown at bound 8 of
`esbmc/github_1068`. With LLVM 23.1.6, Camada 0.27 and Bitwuzla
0.11.1 the reference 6fe6edd88 took 4.41 s, 436e1b19d took 4.91 s
and d6a162dec took 7.51 s in successive runs. The increase was
already visible at c0a00e720 (#2302), before the overflow rewrites
in #2305. In a separate matched diagnostic at c0a00e720, forcing
the earlier unconditional last-page reservation changed wall time
from 15.84 to 9.94 s and peak RSS from 277 to 215 MiB. This
change keeps the current reservation policy.

Clang emits two PHIs at the cleanup switch of get_node. The first
says which edge to take, the second carries the return value. The
loop exit supplies an uninitialised pointer to the second PHI but
its destination tag always routes control to a block that returns
null. Only the other outgoing edge consumes the pointer. The
uninitialised arm nevertheless entered address recovery and the
arithmetic checks on node->links[i]. Removing those checks would
lose coverage of genuine offset overflow.

## Transformation

Index constant outcomes of the branch or switch by incoming block.
For each pointer PHI used exclusively by PHIs on edges out of this
block, record every successor that consumes it. A known destination
outside this set proves that the incoming value has no use on that
execution. Substitute null on that input only. No producer, store,
check or branch is removed. Repeated visits to the block compute a
new value. A later use arriving through another predecessor, including
a backedge, prevents the rewrite. A dynamic, poison or undef tag
does not establish a destination. Metadata users also prevent the
rewrite. The lookup uses one index over the switch cases so the
cost is linear in the number of cases and incoming tags.

## Paired runs

I used release builds with the same tools on CPUs 10–19. Other
work on the host varied, so each comparison uses contemporaneous
runs. Wall times include the frontend.

| Program | d6a162dec | Changed | Peak RSS in MiB | Verdict |
| --- | ---: | ---: | ---: | --- |
| github_1068 | 15.36 s | 7.53 s | 249 → 208 | UNKNOWN at 8 |
| Eight-node control | 76.80 s | 16.46 s | 1098 → 373 | SUCCESSFUL |

The original retained all 14 checks at bound 8. For the completed
control I copied github_1068, changed MAX_NODES from 100 to 8
and removed the --max-k-step 8 cap. Both runs reached the same
12 checks in the final walk and returned SUCCESSFUL. The control
is a local measurement, separate from the imported regression.

The IR fixture checks switch and branch dispatch, a dynamic tag,
a volatile use and a loop-carried use. The C fixtures check matching
and missing elements and preserve an assertion failure on the last
element at both 32 and 64 bits.

Of 282 focused CTest cases, 281 passed. The existing
`vereda/return_address@run2` timed out at 300 s in both local test
runs. Its IR contains no pointer PHIs and the standalone SMT script
was byte-identical between main and this change. With the same
`--no-incremental-bmc --unwind 5` flags plus `--incremental-solver`,
both builds returned SUCCESSFUL in 10.86 and 10.83 s respectively.

Follow-up issues: #2311
