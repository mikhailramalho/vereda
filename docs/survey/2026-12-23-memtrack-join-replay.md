# Replaying heap joins for memory tracking

A merge may lose a scalar equality and turn a concrete heap traversal into
symbolic array reads. The existing cleanup replay saves equalities proved
on the incoming edges for integer inputs outside loops in the entry
function. Use the same alternatives for sequential incremental memory
safety when the leak check depends on array data. Each private walk fixes
one input. Other inputs and allocation failures remain symbolic. Only an
ordinary counterexample ends the search. An inconclusive replay leaves
the original checks intact and costs an extra walk.

Requiring every array read to disappear solved six test3-1 tasks and left
all six test4-2 cases at the third bound. The latter still read Boolean
lifetime flags by constant object ID after all pointer data was resolved.
For memory tracking, permit constant-index Boolean selects while continuing
to check the operands for unresolved data reads. The solver still sees
and checks the flags. Keep cleanup's original criterion.

## Measurements

On f6655fb9b all twelve valid-memsafety tasks timed out in the base at
k = 3. I used the ILP32 wrapper with incremental BMC, k-induction, two
CPUs per task and a 60 second limit. With replay all twelve report
FALSE_MEMTRACK at k = 3. Wall times in seconds follow.

| Task | BER | FNV | JEN | OAT | SAX | SFH |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| test3-1 | 12.41 | 6.41 | 6.31 | 11.42 | 13.72 | 4.61 |
| test4-2 | 0.60 | 0.60 | 0.90 | 0.60 | 0.70 | 0.70 |

Vereda does not emit a violation witness for memory tracking. I checked
the printed inputs independently with GCC -m32 -O0 -fwrapv -fno-builtin,
wrapped malloc and free, and qemu-i386. Every test3-1 run left three
allocations live at count 2 and none at 0 or 1. Every test4-2 run left
two at counts 1 and 2 and none at 0. The printed counts were respectively
2 and 1 for all six hash functions.

The ILP32 and LP64 regression cases cover a fully freed list, a leak
depending on allocation failure and a leak requiring a second input of
19. The last two guard against inadvertently fixing unrelated choices.

With forced malloc success, the allocation-failure case proved safe on
both widths. The safe BER test3-2 timed out on both builds at 60 seconds.
Of 2,360 selected leak, memory safety and induction tests, 2,253 passed
and 107 skipped. This includes rerunning kinduction_incremental after
building its initially missing executable.

Follow-up issues: none
