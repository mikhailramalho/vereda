# Termination with changing steps and zero-terminated scans

## Changing steps

For x updated to x − d and d incremented, a negative step can drive x up
for a long time. Use two finite ranks. First decrease the unsigned modular
distance from d to 2, or enter the second phase. In the second phase require
d ≥ 2 and x + 2d ≤ signed_max + 4. Prove that every continuing transition
stays in this phase and strictly decreases signed x. Widen the envelope by
two bits, keeping the updates at machine width. The envelope bounds the
growth of d while x falls. A signed comparison on d alone loses that fact
when checking whether d can wrap.

Match additions, subtractions and rotations to propose certificates over the
existing transition, including its tracked memory values. The solver checks
the progress condition on all continuing transitions. For a rotation use only
the closed phase and require constant initial steps of at least 2 in the
chosen orientation. Set the envelope for every step using the largest of
those constants, so every input x satisfies it at entry. This handles
Benghazi. The single-step case handles the ATVA 2013 Fig1 loop and the CAV
2013 introduction examples with both scalar and stack storage.

## Byte scans

A scan that advances by one byte has a finite rank given by the unsigned
modular offset difference to an unchanged zero byte of the same object.
An edge excluding zero at the current pointer must dominate the latch.
The difference then strictly decreases, even if a previous scan determined
the starting offset.

Check a single direct call from the entry function, a zero store into a
bounded prefix of a byte allocation, and the path from that argument through
pointer merges and increments. Reject possible clobbers, including copies
through an argument that could alias the source. These restrictions cover
atoi, atol and cstrcat-alloca-2. A stride of two could skip the sentinel.

## Measurement

Compared Release builds against 7e6c213b on SV-Benchmarks eb5dbd4c,
using the YAML data model, `--property termination --max-k-step 1`,
nine workers and a six-second wall limit per run. All 374 termination
tasks from these seven directories were included.

| Directory | Tasks | UNKNOWN to TRUE |
| --- | ---: | ---: |
| array-memsafety | 42 | 12 |
| termination-15 | 46 | 1 |
| termination-crafted | 65 | 1 |
| termination-crafted-lit | 66 | 2 |
| termination-dietlibc | 19 | 4 |
| termination-memory-alloca | 103 | 12 |
| termination-nla | 33 | 0 |

All 32 gains expect true and timed out in nightly 50437141168. There were
140 unchanged TRUE, 15 unchanged FALSE_TERMINATION, 184 unchanged UNKNOWN
and three tasks without a verdict on either side. The shallow bound isolates
early proofs. This sample does not measure full nightly coverage or establish
how many other tools solve these tasks.

Nested resets, sorting progress through array mutations and nonlinear
recurrences remain outside these certificates. In particular the screen
still leaves 4NestedWith3Variables-1, bubblesort-alloca-2 and the cohencu
pair unresolved.

Follow-up issues: #2247
