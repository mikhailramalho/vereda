# Overwritten symbolic provenance indices

On `105a88515`, a direct `Memory::loopCallObjects` probe stored an old
target at symbolic offset i, wrote another byte elsewhere, then overwrote
i through i + n − 1 with another target. The reverse traversal recorded the
newest 1,024 indices per path. At n = 1,023 and 1,024 the old target
disappeared. At 1,025 and 4,096 the old target remained in the result.
This extra edge can propagate call effects to an unreachable object.

The array DAG discovery pass now numbers only indices seen more than once.
A unique store cannot shadow another store to the same term. Each path
carries a bitmap of newer stores in the existing persistent trie, with
64 indices per leaf. Forks share the trie root. At a join, compare only
differing subtrees and intersect the words from live arms. The trie can
grow with the repeated indices in the DAG. The discovery map costs one
entry per distinct index. Unknown aliases still retain both targets.

The regression varies both pointer widths and checks that an old target
survives a conditional overwrite on just one arm. Overwriting the same
symbolic index on both arms removes it even when the new targets differ.

## Direct measurements

Four alternating pairs of release builds on a shared host. Each run took
the median of seven reachability queries on the same 64-bit array DAG.
Forks are diamonds with a distinct store on each arm below the newest
stores. In the last three rows every offset originally held the old
target. In the first two only offset i held it. RSS includes DAG creation.

| Indices | Forks | Main ms | Patch ms | Main KiB | Patch KiB |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1024 | 0 | 0.60 | 0.57 | 18868 | 18908 |
| 1025 | 500 | 11.79 | 3.80 | 20854 | 20896 |
| 4096 | 500 | 29.71 | 15.94 | 26584 | 27232 |
| 16384 | 0 | 60.41 | 49.22 | 47698 | 47988 |
| 16384 | 500 | 52.78 | 54.62 | 51296 | 50952 |

The largest branch case was slightly slower. The old traversal lost
precision on all rows above 1,024. These timings isolate the reachability
query and do not establish an end-to-end verdict gain.

Follow-up issues: none.
