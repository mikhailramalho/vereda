# Last effective writes on repeated array visits

An integer store can change provenance without changing data. The selector
therefore answers two questions for a cell. Was there an enabled store to
the cell? Which was the last enabled replacement? An isolated integer load
stored straight back under the same guard counts only for the first question.
Its value has no other uses. Access checks still run on the representative
iteration. Other reads that can observe the output invalidate the proof.

For a complete affine stream, remove the stride's factors of two. The odd
part has an inverse in the remaining address bits, so the visits form one
residue class. Pick its last member before the trip count. This requires
proving that every enabled address follows the proposed recurrence and that
each stream touches or replaces its cell on every iteration. Complete dense
lanes can reuse the compact tile lowering. The existing frontier, opposing
and tile proofs still run first.

For incomplete streams, a short address range or a comparison on the index
can propose a shorter period or an earlier endpoint. Neither is evidence
of coverage. For an arbitrary target cell and iteration with an enabled
replacement, the selector must return a real matching replacement at least
as late. This includes the actual last replacement and excludes all later
candidates. Repeat for touches when copies occur. Resolve writes within the
same iteration in execution order. A failed proof leaves the ordinary walk
available.

## Measurements

Compared Release builds of 604be7fe6 plus #2568 with and without this
change. The 95 array-invariants rows used their declared architecture and
property, incremental k-induction with step 2, a 60 second measurement limit
and 4 GiB per process. Both produced 91 expected verdicts. The same four
rows timed out (array_init_var_plus_ind and its 2 and 3 variants, and
array_tiling_poly6). The rewnifrev query with -m32 and --unwind 1 was
byte-identical. Three runs per binary took 0.65 to 0.68 seconds.

Across 21 generated small loops at each of -m32 and -m64, 34 of 42 runs
summarised at unwind 1, up from one. All 42 at unwind 32 agreed with
explicit unrolling. Potential aliases, observed loads, dependent reads and
independent nondeterministic guards fell back at both widths. Address-wrap
probes for two guarded lanes and three mixed lanes returned the expected
verdicts on all eight runs, including false twins. Those probes exercise
Vereda's modular addresses under unreach-call, outside defined C indexing.

Follow-up issues: none
