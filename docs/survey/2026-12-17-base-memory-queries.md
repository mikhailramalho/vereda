# Memory observations and single-bound queries (#1600)

## What changed since the LDV investigation

I used the six LP64 inputs named in [the original investigation](2026-12-11-ldv-base-k1.md).
At 1ee3c4ce3 the printed combined queries for usb-storage and zr36016
contained 25,836,803 and 1,242,844 bytes respectively. Both runs were still
solving at the 300 s limit. Replacing lambda side equations alone left both
sizes unchanged. The memory graph was also reachable through conditional
object placement and guarded execution restrictions.

## Which facts reach the solver

Stores and array choices already have typed expression nodes. Read through
them at the observed index, using an equality for each possible alias and
the original guard for each join. A copy leaf uses its pre-copy definition.
Havoc retains the same arbitrary array inside the region and reads the
previous array outside it. Memoization by array and index keeps shared
suffixes shared. A separate assertion about a fresh lambda symbol is no
longer needed. This is pointwise evaluation of the original definitions.
Equal symbolic indices agree by congruence, including the arbitrary values
of havoc. The same term supplies the model read for a trace, survives
renewal and can be used in an incremental suffix or candidate check.
Non-memory definitions are replayed as before.

For a single-bound, single-property solve with nonincremental solver mode,
try one sufficient query when a layout constraint exceeds 256 nodes.
The size threshold limits extra work on small inputs. The first pending
safety obligation takes priority. In the absence of safety obligations,
the last pending bound cut can demonstrate incompleteness. Unsupported
coverage still has its own earlier phase. A reachable cut can change which
loop is reported. Other pending cuts remain unchecked.

For a large selected query, take both children of a conjunction and one
child of each disjunction, preferring a small right arm, stopping at other
operations. Their conjunction implies the selected query. Propagate only
its implied literals and constant equalities through Boolean guards. A
constraint evaluated to true under these facts is redundant. Keep the
original constraint whenever evaluation is inconclusive.

Record layout rows in placement order, including late exposure. Give all
objects aligned slots from the first permitted address. Reserve the exact
size when constant and require a symbolic size to fit one page in this
attempt. Leave a gap after each inclusive end. Check the arithmetic at
wider precision and abandon the attempt on overflow or unusual alignment.
Inductively, the running end on any path is bounded by the end of the
previous slot, even if a conditional object was absent. Each row therefore
satisfies the original ordered, nonwrapping placement, including the
fresh alternative at a reusing allocation. Base and size tables and code
address exclusions retain their constraints. No input pointer or memory
contents are fixed.

Only SAT can settle a check in this instance. A failed attempt renews the
solver with all original constraints and runs the ordinary decision
procedure. A changed constraint epoch prevents using a prepared query.
The optimization is disabled for incremental solver state, multi-property
enumeration and incremental BMC. The exact read expansion applies to all
modes. No model from a failed attempt supplies a witness or proof lemma.

## Measurement

Release, LLVM 23, Bitwuzla 0.11.1, concurrent runs pinned to CPUs 0–9
alongside build work. Single observations with a 300 s wall limit, using
the same property and witness options as the earlier survey. The SMT dump
still describes the whole bound. Solver time excludes counterexample
printing and witness generation.

```sh
python3 vereda.py --bin build/vereda --clang "$CLANG" "$INPUT" -m64 \
  --unwind 1 --property-file "$SV/c/properties/unreach-call.prp" \
  --witness "$D/witness.yml" --dump-smt-too --dump-dir "$D"
```

| Task | Walk s | Solve s | Property result | Reported location |
|---|---:|---:|---|---|
| cyttsp_spi | 0.640 | 0.015 | UNKNOWN | main 3973 |
| broadcom | 1.725 | 0.366 | UNKNOWN | main 4801 |
| qlogicfas408 | 0.252 | 0.019 | UNKNOWN | main 6318 |
| usb-storage | 9.921 | 4.668 | FALSE_REACH | ldv_blast_assert 6144 |
| az6027 | 0.601 | 0.018 | UNKNOWN | main 9784 |
| zr36016 | 0.734 | 0.025 | UNKNOWN | main 2383 |

Usb-storage took 30.655 s overall. Its trace chooses callback 4, visits
bus_reset and usb_stor_port_reset and reaches the modeled mutex error.
The emitted YAML ends at ldv_blast_assert line 6144 column 11. The five
UNKNOWN runs reached harness cuts. In particular the separate formatting
cut in zr36016 remains unresolved. A harness cut says nothing about
unbounded safety or the feasibility of a different cut.

## Differential checks

The address tests compare limited and full queries for SAT and UNSAT at
both pointer widths. They cover conditional and zero-sized objects, late
layout, symbolic sizes, guards and a rejected disjunct. Some full formulas
are SAT only after renewal. Lambda tests compare reads with scalar
definitions, exercise equal symbolic indices, overlapping moves, partial
havoc and rollback, and check that observing a read adds no equation.
