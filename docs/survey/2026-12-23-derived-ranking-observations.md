# Derived observations for termination ranking

Part of #2247. After ordinary ranking fails, keep the relation and try a
larger coordinate system in the existing lexicographic synthesizer.
The rank is linear in the observations, which can themselves be nonlinear
functions of the header state. Neither an observed comparison nor a
decrementing store establishes progress on its own.

An ordered comparison in the post-state expressions suggests a minimum and
maximum of the compared header coordinates. Traverse the scalar DAG once,
stopping at array reads. Match terms rather than source names or the
spelling of the conditional update. This covers both register values and
fixed cells. Each distinct pair uses its original bit width and comparison
signedness for both projections. An initial experiment checked strict
descent of a minimum and ascent of a maximum directly. Passing both
observations to synthesis also permits combinations, ties and either
direction of progress.

The other new observation reads an integer cell of an entry-block
alloca. Both snapshots evaluate the same pure address expression from
their own header phis, with no branch facts. A read outside the object
maps to zero, which lets an index move to one past the end. This changes
neither a program read nor an access check. In the alternating-cell
negative test the old cell decreases on every iteration but the new cell
is reset to one. Reusing the old address would prove a false result.

With an arbitrary starting index the new cell alone still left a possible
stutter at a negative index. When every external incoming index is a
constant, try the lower and upper endpoints independently. Only a bound
preserved by all continuing transitions, including modular wrap, can
restrict the relation. This works in either direction. The solver still
has to prove progress over the resulting relation. A failed attempt leaves
the other termination and nontermination checks available.

## Measurements

Compared 37c5ddac8 and the change with Clang 23 Release, Bitwuzla,
`--property termination --max-k-step 1`, both -m32 and -m64. All five
listed positive inputs changed from UNKNOWN to TRUE on both widths. The
first three have a TRUE termination property in the local SV-Benchmarks
YAML files. The other two lack that property and are controls only.
LexIndexValue-Pointer-1, -2 and -3 remained UNKNOWN on both widths.
The proof requires a fixed static root and does not infer an allocation
or valid offset for a moving heap pointer.

The LP64 table uses a measurement build toggling the new fallback on
the same binary. Queries count solver calls in the ranking callback.
Nodes count term arena entries in the isolated ranking state, excluding
later BMC. Wall time includes the frontend. All rows took 0.20 s each
way at its reporting precision. Single runs assess cost, not speedup.

| Input | Queries | Nodes | Verifier ms | Peak RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| TelAviv-Amir-Minimum | 4 → 11 | 30 → 49 | 36 → 36 | 45,816 → 45,816 |
| TelAviv-Amir-Minimum-alloca-2 | 4 → 11 | 92 → 111 | 31 → 37 | 48,440 → 48,392 |
| LexIndexValue-Array-1 | 1 → 10 | 44 → 114 | 14 → 18 | 45,820 → 45,880 |
| TelAviv-Amir-Minimum-alloca | 4 → 11 | 92 → 111 | 35 → 37 | 48,400 → 48,264 |
| LexIndexValue-Array-2 | 1 → 10 | 44 → 114 | 15 → 20 | 45,284 → 45,212 |

Both widths retained FALSE_TERMINATION on the stuttering and wrapping
minimum controls at k=2. On LP64 these went from 5 to 6 and 6 to 7
queries respectively. At k=3 all indexed reset and alias controls stayed
UNKNOWN. The alternating-cell case went from 2 to 10 queries and 56 to
110 nodes. The existing changing-step proof and its nonterminating twin
each still needed one ranking query. The new reverse-index case proved
TRUE with 12 queries and 186 nodes, versus UNKNOWN with one query and
60 nodes.

Follow-up issues: #2247
