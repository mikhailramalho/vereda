# Restrict exit leak checks to each word’s possible targets

One overwritten byte can prevent the whole-pointer shortcut for an entire
heap vector. At exit the old scan then compared every byte of every word
with every possible target of that block. Most of those comparisons cannot
match. A failed malloc makes a word’s provenance symbolic even when it can
name just one heap object, so a constant-only shortcut missed the C example.

Collect the IDs of every distinct byte provenance using the existing pointer
candidate analysis, including integer provenance. Intersect the union with
the original block targets. Unknown origins or a possible integer address
keep the full scan. The byte comparisons and address checks still run for
each retained target. No target follows from the first byte alone. The
pre-exit graph, typed slots and symbolic extents keep their previous rules.

## Reproduction

Release build at d403524df, LLVM 23. For the isolated test, allocate an
eight-byte aligned heap vector of N pointers and N separate 16-byte heap
objects with existence true. Store each pointer in its slot and root the
vector. Time only Memory::trackLeaks at exit with clock(), with or without
an i8 store of zero at offset zero. CPU seconds are medians of three paired
runs.

| N | Mixed before | Mixed after | Intact before | Intact after |
| --- | --- | --- | --- | --- |
| 500 | 0.1159 | 0.0189 | 0.0093 | 0.0098 |
| 1000 | 0.3763 | 0.0387 | 0.0161 | 0.0178 |
| 2000 | 1.9356 | 0.0847 | 0.0368 | 0.0372 |
| 4000 | 8.8519 | 0.1794 | 0.0779 | 0.0772 |

Retained term counts agreed at every size.

For the C probe, run this with -m64 --no-incremental-bmc --memory-leak-check
--no-reachable-memory-leak. Use an integer literal for N. Leave out the last
store for the intact control.

```c
#include <stdlib.h>
void **root;
int main(void) {
  root = malloc(sizeof(void *) * N);
  for (unsigned i = 0; i < N; ++i)
    root[i] = malloc(16);
  *((unsigned char *)root) = 0;
}
```

| Probe | Walk before | Walk after | Total before | Total after |
| --- | --- | --- | --- | --- |
| mixed1000 | 2.898 | 0.281 | 7.341 | 4.879 |
| mixed2000 | 10.346 | 0.535 | 20.252 | 10.329 |
| whole1000 | 0.255 | 0.238 | 0.702 | 0.803 |

These single paired runs report seconds. All probes reported FAILED on
both builds. They allow allocation failure and measure cost only. Solver
work remains even when the walk shrinks. All 505 leak and memtrack tests
in the Vereda suite passed.

## Checks

The new 32- and 64-bit regressions copy one low byte from another pointer.
The destination remains inside its allocation. Losing the source’s own
slot must still report a leak.

Differential checks compared 48 small cases at both widths. A three-pointer
heap vector combined byte copies, integer conversions, symbolic assignments,
high and low byte changes, one-past pointers, freeing and aliasing with a
retained, lost or aliased last slot. All verdicts agreed. Ten valid-memsafety
tasks from SV-COMP also matched with a 15-second measurement limit. These
were ldv-memsafety/memleaks_test{1-1,1-2,1-3,10-1,10-2,11},
memsafety/global-atexit-{2,5} and heap-manipulation/{dancing,dll_of_dll-1}.
Both runs timed out solving dll_of_dll-1. The nine other tasks completed.

Follow-up issues: none
