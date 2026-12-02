# Expired-local checks on MemSafety (#635, #678)

Recorded 2026-12-01. Measures #678 (merged as 4f76d229), with its fix that
follows a local's lifetime only where the local can be reached after its
end, against its base (main at 6050a9b8, the bounds checks of #677).

BenchExec 3.37, valid-memsafety, 60 s CPU, 4 GB, sv-benchmarks f3feef51, on
one machine (two Xeon E5-2698 v4, 2.2 GHz), 20 runs at once with a physical
core each. The tasks are MemSafety-Arrays (71), MemSafety-Heap (352),
MemSafety-LinkedLists (134) and every tenth task of MemSafety-Juliet (442).

| binary | correct | wrong | unknown | error (timeout, memory) | CPU |
| --- | ---: | ---: | ---: | ---: | ---: |
| base | 180 | 0 | 585 | 234 | 14,694 s |
| #678 | 230 | 0 | 536 | 233 | 14,710 s |

#678 gains 50 FALSE_DEREF answers and loses none: 43 Juliet CWE590 tasks
(uses of stack memory out of its scope, which base answered as FALSE_FREE,
the wrong property), six memsafety-ext3 tasks (`scopes1`, `scopes3`,
`scopes4-2`, `scopes5`, `getNumbers2`, `getNumbers4-2`) and
`memsafety-cve/json-c`, which base could not finish. `memsafety-cve/stb_1`
(expected FALSE_FREE) went from a timeout to running out of memory; neither
binary answers it. CPU is the same overall, and 249 s against 252 s on the
180 tasks both answer.

Two earlier runs of this comparison were discarded: in the first, another
job shared the cores; in the second, the head binary was rebuilt while it
ran, and 85 tasks failed to start.
