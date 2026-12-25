# Remove the property-directed search from parallel induction

#2667 ran an IC3 search in its own thread beside the inductive step, for
programs with one loop header, one entry valuation and one integer transition.
It is removed: work on property-directed search and on extra threads is paused,
and the conditions fit few programs. The survey entry of 2026-12-24 keeps its
design and measurements.

Four hardware tasks need it, all with `--k-induction-parallel` and a 90 s limit:

| Task | With the search | Without |
| --- | --- | --- |
| btor2c-eagerMod.Heap | TRUE, 28 s | timeout |
| btor2c-lazyMod.Heap | TRUE, 24 s | timeout |
| btor2c-eagerMod.resistance.2.prop3-back-serstep | TRUE, 3 s | timeout |
| btor2c-lazyMod.resistance.2.prop3-back-serstep | TRUE, 3 s | timeout |

Sequential induction, the default of the full benchmark run, never used it.
