# External loop invariant generators for the k-induction step (#35)

Recorded 2026-12-07.

The invariant hook for the inductive step (#35) takes candidate conditions
over loop-header phis and scalar memory cells from any source, checks each in
the base case and in the step, and drops those that fail. A generator
therefore never has to be sound; it only has to be useful, cheap and
reachable from Vereda's IR. This entry compares the tools that could feed the
hook, runs those that install without root in minutes, and picks one to
connect first.

Every fact about versions, licenses and LLVM support below was read from the
project's repository, release page or bundled files on 2026-12-07; where a
fact could not be checked, the text says so.

## Tasks

Three loop tasks where Vereda's step is inconclusive:
`loop-invariants/const.c` (needs `s == 0`), `loop-invariants/eq1.c` (needs
`w == x && y == z` over unsigned ints) and
`infeasible-control-flow/conflict_branch4.c` (needs `a == 0 && st == 0`; the
loop runs 200000 times). All three expect TRUE.

Three heap tasks, all expecting TRUE for unreach-call:
`array-fpi/s1if.c` fills a malloc'd array of N ints with 1 and sums it
(needs `forall j < i. a[j] == 1` and `sum == i`);
`list-properties/simple-2.i` builds a list of unbounded length in a loop,
setting `h = 1` in each node, then walks it and checks `h == 1`;
`heap_ptr_walk.c` (written for this survey, below) fills a malloc'd block
through `int *p` with `++p` up to `a + n`, then reads it back the same way and
checks `*q == 7`. A search of the Arrays, Heap and LinkedLists directories
found no small TRUE unreach-call task with explicit pointer arithmetic over a
malloc'd block outside `uthash-2.0.2`, whose tasks are 4 to 12 KB of `main`.

```c
unsigned int n = __VERIFIER_nondet_uint();
if (n == 0 || n > 1000000) return 0;
int *a = malloc(n * sizeof(int));
if (!a) return 0;
for (int *p = a; p != a + n; ++p) *p = 7;
for (int *q = a; q != a + n; ++q) __VERIFIER_assert(*q == 7);
```

All runs are ILP32, on cores 60 to 69, one tool at a time, with a 300 s limit.
Vereda at 4579a614 with `-m32 --k-induction` gives UNKNOWN on const (10 s),
eq1 (18 s) and conflict_branch4 (0.3 s) and runs past 60 s on the three heap
tasks.

## Comparison

| Tool | Version checked | License | LLVM | Domains | Installed here | const / eq1 / conflict_branch4 | Heap tasks |
|---|---|---|---|---|---|---|---|
| Crab (library) | master b1eeb1a, 2026-09-11; no tags | Apache-2.0; optional Apron LGPL-2.1, ELINA LGPL-3.0, PPLite GPL-3.0 | none (C++14, Boost >= 1.65, GMP) | intervals, congruences, zones, octagons, wrapped intervals, disjunctive intervals, boxes, terms, array smashing and adaptive arrays, region (memory); polyhedra through Apron, ELINA or PPLite | built from git, about 11 min on 6 cores | hand-built CFGs: zones and octagons prove all three; intervals prove const and conflict_branch4; 0.1 s for all runs | region domain loses list facts; array smashing joins stored values with the initial contents |
| Clam (Crab's LLVM front end) | master e80f9745, 2026-09-11 | Apache-2.0 | LLVM 18.1 only | Crab's; memory through sea-dsa regions | not built: needs LLVM 18 with CMake files (1 GB release) plus sea-dsa and llvm-seahorn | not run | not run |
| IKOS | v3.5, 2024-12-31; last commit 2025-04-24 | NOSA 1.3 | LLVM 14.0.x only | intervals, congruences, DBM, gauges, Apron box, octagon, polyhedra | not built (LLVM 14) | not run | not run |
| SeaHorn | main 2026-12-07 (LLVM 14); dev18 branch (LLVM 18.1) | BSD-style (CMU) | 14 or 18 | invariants come from Clam (Crab) and Spacer | not built | not run | not run |
| Frama-C Eva | 33.0 Arsenic, 2026-07-24 (34.0-beta tagged 2026-11-13) | LGPL-2.1-only | none (own C front end) | cvalue (intervals, congruences, small sets, base-and-offset pointers), equality, symbolic locations, gauges, octagon, multidim arrays, bitwise and others | prebuilt bundle, 244 MB, runs in place | const and conflict_branch4 proved; eq1 not (unsigned); 0.5 to 0.6 s | simple-2 proved through one summary per allocation site; `*q == 7` known at the read in heap_ptr_walk; s1if not proved |
| Goblint | svcomp27, 2026-11-18 (release 2.9.0, 2026-11-20) | MIT | none (CIL, OCaml) | intervals, exclusion sets, enums, congruences, bitfields, Apron octagons, polyhedra and affine equalities, variable equalities, regions, malloc wrappers | SV-COMP archive, 76 MB; needs glibc 2.43, run through a local glibc 2.43 loader | const and conflict_branch4: witness invariants in 0.2 to 0.3 s; eq1 not (unsigned) | simple-2 and heap_ptr_walk TRUE, but no heap fact exported; s1if UNKNOWN |
| CPAchecker | 4.2.2, 2025-12-01 (4.3 published 2026-11-18 only as an "image" archive, not tried) | Apache-2.0 | none (Java 21) | predicate abstraction, k-induction with data-flow invariants, value analysis | unix zip, 160 MB | all three, with the needed invariant in the witness, 3.2 to 3.5 s, 330 to 400 MB | all three UNKNOWN at the 300 s CPU limit, no witness |
| Ultimate Automizer | 0.3.2, 2026-11-18 | LGPL-3.0-or-later with an Eclipse exception; bundles MathSAT (research and evaluation use only) | none (Java 21) | trace abstraction with interpolation | release zip, 107 MB | all three, with the needed invariant in the witness, 7.5 to 7.7 s, 330 to 390 MB | all three time out at 320 s |

## Findings per tool

### Crab

Crab (https://github.com/seahorn/crab) is a C++ library with no LLVM
dependency. Its README lists C++14, Boost >= 1.65 and GMP as the only
requirements; MPFR and FLINT come in only with Apron, ELINA or PPLite. The
LLVM pin belongs to Clam, not to Crab, so a library use from Vereda avoids it
entirely. Vereda would build Crab's CFG itself from its own IR.

To see what Crab's domains give, the three loop tasks were written as Crab
CFGs by hand (`tests/domains/vereda_tasks.cc` in a copy of Crab's test tree)
and run with intervals, zones (split DBM), octagons (split octagons) and
wrapped intervals. Header invariants:

- const: every domain gives `s = 0`.
- eq1: zones give `x-w<=0, w-x<=0, z-y<=0, y-z<=0`; octagons give
  `w-x = 0; y-z = 0`; intervals and wrapped intervals give nothing.
- conflict_branch4: every domain gives `a = 0, st = 0, SIZE = 200000`,
  `0 <= c <= 200000`.

Zones prove every assertion of the three. All runs took 0.1 s together. The
CFGs use mathematical integers, so `++w` cannot wrap; Crab's relational
domains are not sound for unsigned wraparound, but the hook rechecks each
candidate on bitvectors, so a wrong candidate costs only a solver call.

Heap. Crab models memory with a region domain over regions that the front end
(Clam, through sea-dsa) computes. Crab's own test `region-3` is a list built
in a loop and then walked; both assertions stay warnings, and the test's
comment says the second would need the first loop unrolled once. Its
`array_smashing` test "forall 0 <= i < n. a[i] = 123456" ends with
`A.smashed -> [0, 123456]`: a smashed array takes weak updates, so the stored
value is joined with the initial contents. On a malloc'd array the initial
contents are unknown, so s1if's `a[j] == 1` would be lost the same way.

Build. The test library instantiates every domain and took about 11 minutes
on 6 cores (two builds of 640 s each, the first stopped by an error in the
hand-written test). Vereda would instantiate only the domains it uses.

### Clam

Clam (https://github.com/seahorn/clam) is Crab's LLVM front end. Its
`CMakeLists.txt` on master and on `dev18` sets `CLAM_LLVM_VERSION 18` and
`CLAM_LLVM_VERSION_MINOR 1`; branches `dev10` to `dev18` follow earlier
releases, one per LLVM major. The README says bitcode is not compatible
across majors and the Clam tools must read bitcode from the same release.
Clam can write its invariants back into the bitcode as assumptions
(`--crab-opt add-invariants --crab-opt-invariants-loc loop-header`), which is
the closest any tool comes to Vereda's IR, but it reads only LLVM 18 bitcode
and Vereda's is LLVM 23. Not built here: no LLVM 18 with CMake files is
installed, the release is 1 GB, and sea-dsa and llvm-seahorn must be built at
the same pin. Its translator from LLVM IR to Crab's CFG (Apache-2.0) is the
reference to read when writing Vereda's own.

### IKOS

IKOS (https://github.com/NASA-SW-VnV/ikos) requires LLVM 14:
`frontend/llvm/CMakeLists.txt` stops with "LLVM 14 is required." for any other
version. Latest release v3.5 on 2024-12-31, last commit 2025-04-24. License
NASA Open Source Agreement 1.3. Its domains are listed in
`analyzer/README.md`. It writes check results to `output.db`; invariants are
printed only through the debugging intrinsic `__ikos_print_invariant`. Crab
ships `IKOS_LICENSE.pdf`, so part of Crab's code comes from IKOS. Not tried.

### SeaHorn

SeaHorn (https://github.com/seahorn/seahorn) finds LLVM 14 on `main` and
LLVM 18.1 on `dev18`. Its invariants come from Clam (Crab) and from Spacer
in Z3. It adds Z3, Yices and sea-dsa to Clam's weight and offers nothing as an
invariant source that Clam does not. Not tried.

### Frama-C Eva

Frama-C 33.0 Arsenic (release page at
https://git.frama-c.com/pub/frama-c/-/releases) ships a Linux x86-64 bundle
(`frama-c-linux-x86-64-33.0-Arsenic.run`, a makeself archive); its payload
was unpacked with `tail | tar` without running the installer, and
`bin/frama-c` runs in place. License LGPL-2.1-only (opam file). It parses C
itself, so it needs no LLVM, and its results are in terms of C source.

Run with `-machdep x86_32 -eva -eva-precision 3 -eva-domains
cvalue,octagon,equality,symbolic-locations` (plus `multidim` on the heap
tasks) and `-eva-annot main`. A file with `#include <stdlib.h>` was added to
the command line so that Eva uses its malloc builtin; without it s1if
declares malloc itself and Eva treats every access as invalid.

- const: `s ≡ 0` at the loop body; proved.
- eq1: not proved; `reach_error` is reached. A copy with `int` instead of
  `unsigned int` is proved, so the octagons drop the unsigned variables.
- conflict_branch4: `st ≡ 0`, `0 ≤ c ≤ 199999`; proved.
- simple-2: proved. Eva keeps one weak base per allocation site
  (`__malloc_w_main_l538.h ∈ {1} or UNINITIALIZED`), which is exactly the
  heap fact the task needs.
- heap_ptr_walk: `*q ≡ 7` at the read, with five alarms left open
  (`\valid(p)`, `\initialized(q)`, `\valid_read(q)` and two pointer
  comparisons); the call to
  `reach_error` is not reached under those alarms.
- s1if: not proved; `sum[0] == N` needs a relation with the array contents.

Each run took 0.5 to 0.9 s. The obstacle is export: `-eva-annot` writes only
ranges of the l-values each statement reads, so neither relations nor heap
summaries leave Eva at a loop head. Getting them out needs an OCaml plugin
against Eva's API, and the result is still C source to map onto IR through
`dbg.value` and `dbg.declare`.

### Goblint

Goblint (https://github.com/goblint/analyzer) published an SV-COMP 2027
archive (tag `svcomp27`, 2026-11-18) with a prebuilt binary; release 2.9.0
(2026-11-20) is source only (opam). License MIT. The binary needs glibc 2.43
and this machine has 2.42, so it ran through the loader of Debian's
`libc6_2.43-8` unpacked in a scratch directory, with
`pre.custom_includes` pointing at the archive's stub headers. Runs used the
archive's own configurations (`conf/svcomp27/level01` to `level05`; level05
uses Apron polyhedra) and write YAML witnesses (format 2.1) with loop
invariants.

- const: `s == 0U`, TRUE in 0.2 s.
- eq1: UNKNOWN at every level, no invariant, up to 1.9 s. The signed copy is
  TRUE with `(long long)w == (long long)x` and `(long long)y == (long long)z`,
  so the relational domains drop unsigned variables.
- conflict_branch4: `SIZE == 200000`, `a == 0`, `st == 0` and bounds on `c`,
  TRUE in 0.3 s.
- simple-2: TRUE in 0.3 s with an empty witness.
- heap_ptr_walk: TRUE in 0.3 s; the witness has only `1U <= n` and
  `n <= 1000000U`.
- s1if: UNKNOWN; the witness bounds `N`, `i` and `sum[0]` and lists `sum[0]`
  exactly only for the first four iterations.

So Goblint proves the heap tasks with internal heap state but writes none of
it into the witness.

### CPAchecker

CPAchecker 4.2.2 (Zenodo record 17777566, 2025-12-01), Apache-2.0, Java 21,
run with `--svcomp26 --32 --heap 8000m`. Release 4.3 was published on
2026-11-18 (Zenodo record 24365076) only as `cpachecker-4.3-image.tar.gz`;
I did not check what that archive holds.

- const: `s == (0U)`, TRUE in 3.2 s (330 MB).
- eq1: `((x == w) && (z == y))`, TRUE in 3.5 s (400 MB), from its data-flow
  configuration.
- conflict_branch4: a three-way disjunction that implies `a == 0`,
  `st != 1` and `SIZE == 200000`, TRUE in 3.4 s, from predicate analysis.
- s1if, simple-2, heap_ptr_walk: UNKNOWN when the 300 s CPU limit ran out
  (wall time 284 s, 287 s and 58 s; up to 1.3 GB). No witness.

### Ultimate Automizer

Ultimate Automizer 0.3.2 (https://github.com/ultimate-pa/ultimate/releases,
2026-11-18), LGPL-3.0-or-later with an extra permission for Eclipse; the zip
bundles Z3, CVC5, Bitwuzla, Golem and MathSAT, whose license allows research
and evaluation use only.

- const: `s == 0`; eq1: `y == z && w == x`; conflict_branch4:
  `st == 0 && a == 0`. TRUE in 7.5 to 7.7 s each, 330 to 390 MB.
- s1if, simple-2, heap_ptr_walk: no result within 320 s.

### Correctness witnesses as a source

The witness format (https://gitlab.com/sosy-lab/benchmarking/sv-witnesses,
user guide `user-guide/Witness-Format.md`) places a `loop_invariant` "at the
sequence point directly before the evaluation of the controlling expression
of the iteration statement", given by file, line, column and function, as a
`c_expression` or an `ext_c_expression`. Its changelog says version 2.4 added
memory-safety correctness witnesses with `predicate_definition_set` entries
and the keywords `\canAccess` and `\separated`, so list and array shapes can
now be written down; none of the producers above wrote one for these tasks.

Two tools wrote the invariant each loop task needs, in 3 to 8 s.
Their expressions are plain C with casts (`(long long)x`), suffixes (`0U`)
and bit masks (`(N & -536870912) == 0`), so a hand-written expression parser
would have to follow C's conversions. §7.5 of `docs/plan.md` already rejects
a parser for validating witnesses in favour of splicing each invariant into
the source and letting clang compile it; the same splice serves import. Put
the expression inside the loop's controlling expression,
`while ((marker(expr), cond))`, which is the witness's evaluation point, and
clang turns it into an IR value in the loop header; the walker reads the
marker's argument as the candidate and drops the call. Mapping through
`dbg.value` (header phis) and `dbg.declare` (allocas) is then needed only to
report Vereda's own invariants, not to read others'.

## Dynamic memory

None of the tools gives the hook a heap fact it can use today. CPAchecker and
Ultimate Automizer give no answer within 300 s. Goblint proves simple-2 and
heap_ptr_walk but exports only scalar bounds. Frama-C Eva holds the right
facts (per allocation site: every node's `h` is 1; every initialized int of
the block is 7) but exports only read-site ranges. Crab's region domain and
array smashing lose them on the same shapes through weak updates. No tool
proves s1if, which needs a relation between `sum[0]` and the array contents.

The hook takes conditions over header phis and scalar memory cells. A heap
invariant must instead name one of Vereda's memory objects and a range of
offsets in it: "bytes `[0, 4*i)` of the object `a` points to hold 7 in each
int" for an array, "every object allocated at this call has `h == 1` at
offset 0" for a list. In Vereda's model the first is a condition over one
object's byte array, which the array loop summaries already build as a
lambda; the second quantifies over all objects from an allocation site, so it
would be checked as an assumption at each allocation and each store into
such objects rather than as a formula at the header. Allocation sites in C
source (Eva's `__malloc_main_l538`, Crab's allocation tags) map to Vereda's
objects through the malloc call's debug location. This is deferred until some
source exports such facts (ISSUE-B).

## Recommendation

Connect Crab first, as a library inside Vereda, with Vereda's own translator
from IR to Crab's CFG. #35 already names Crab, and the runs above support
it: zones alone give the three loop invariants in a fraction of a second,
the license is Apache-2.0 like Vereda's, Crab has no LLVM pin, and its
results come back over the variables Vereda chose, so no debug-info mapping
is needed.

How:

1. Build Crab with FetchContent at a pinned commit, without Apron, ELINA,
   PPLite or LDD. PPLite, which `docs/plan.md` §6 names for polyhedra, is
   GPL-3.0: linking it would make the distributed binary GPL-3.0. Decide
   that before enabling it. Boost and GMP are the only new dependencies.
2. In `analysis`, translate the function holding the loop: one Crab variable
   per integer SSA value and per scalar cell the hook already tracks; add,
   sub and multiplication by a constant as Crab arithmetic; icmp feeding a
   branch as `assume` on each edge; select, phis and integer casts as
   assignments; anything else, including calls and loads from other memory,
   as `havoc`. Signedness and wraparound may be ignored: the hook rechecks.
3. Run zones, then octagons if zones give nothing new, read the header's
   constraints as `(value, coefficient)` lists, and let `encode` build each
   as a candidate. Instantiate only those domains to keep compile time low.

Effort: about one to two weeks, most of it the translator and its tests on
the three tasks above. Clam's `lib/Clam/CfgBuilder.cc` alone is 5833 lines
against LLVM 18, but it covers memory, calls and much more than the scalar
subset the hook needs.

Second, and before investing past that: import invariants from YAML
witnesses through the clang splice, and use it once as a measurement. Run
`--k-induction` with CPAchecker's or Goblint's invariants on
ReachSafety-Loops to count the tasks that invariants would turn into proofs.
That bounds what any native generator can gain. As a runtime dependency it is
not worth it: a JVM, 3 to 8 s and 330 to 400 MB per task, a tool that often
proves the task itself, and MathSAT's license in Ultimate's bundle. Goblint
is the lighter witness source (MIT, under 2 s) but drops unsigned relations.

Not worth pursuing now:

- Clam as a separate process: its README says it reads only bitcode from
  LLVM 18, and Vereda's IR is LLVM 23; feeding it a second compile of the
  source with clang 18 brings back the debug-info mapping. Porting it means
  following it across five LLVM majors together with sea-dsa.
- IKOS: LLVM 14 only, no invariant export, no commit since 2025-04, and the
  NOSA license.
- SeaHorn: pinned to LLVM 14 or 18, heavy, and its invariants come from Clam.
- Frama-C Eva: strong heap reasoning, but exporting loop-head states needs
  an OCaml plugin and gives C-level facts; revisit it as a heap source if
  ISSUE-B goes ahead.

Follow-up issues: ISSUE-A (witness import through the clang splice, and the
headroom measurement), ISSUE-B (candidates over heap objects).
