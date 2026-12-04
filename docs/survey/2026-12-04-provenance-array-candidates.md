# Follow provenance values through stored arrays

A bodyless call follows pointers stored in the objects passed to it. The
object ID of a loaded pointer can be a select from a provenance array
whose stores already describe every possible value. Previously candidates()
treated the select as an unexplained memory read. That gave the containing
object edges to every exposed object, including unrelated caller locals.

The candidate walk now follows the select's array. A store contributes its
stored provenance and the array below it, an array choice contributes both
arms, and a constant array contributes its fill value. Ignoring the read
index is conservative because every possible array value remains covered.
Each array node is visited once and at most 256 array nodes are expanded.
An unexplained symbol retains the existing exposed-object fallback.
Exhausting the budget on a known array falls back to the exposed objects
too; 2026-12-04-capped-provenance-exposure-proof.md shows why that covers
the unvisited tail.

The original reproducer uses the #409 stream model with its two
workarounds removed. Main at ebbd4b6d reports the final assertion false;
the change proves all twelve checks. A reduced C regression captures the
same store through a joined global pointer without requiring a model
override. Its assertion fails on main and passes with the change. Both
positive and inverted-assert tests run on ILP32 and LP64.

A memory-stage unit test checks store chains, choices of arrays, unknown
array symbols and budget exhaustion on both data models. Actual target
objects must remain writable through the bodyless call, while an unrelated
object remains untouched when all candidate values are explained. The
budget test hides a private target in owned storage below 300 stores.
The baseline library fails the unit test's unrelated-object assertion.

## Validation and timing

The final implementation retains vector<Term> for ordinary candidates and
uses a separate inline array worklist. An earlier combined pair worklist
showed a 5-6% neural-program solve-time increase in confirmation runs.
Both neural programs have byte-identical SMT dumps across main, that
prototype and the final implementation. The dumps cover every emitted
bound through k=3, with comments removed. These comparisons establish no
change to the serialized formulas; they do not identify the timing cause.

All builds and measurements ran here with LLVM 23.1.6 and camada 0.27.
The final paired screens used CPUs 30-34, one worker per physical core;
the sibling CPUs 70-74 were reserved for this agent as well. Builds and
regression suites used up to ten workers outside the timing screen.

The existing eighteen-case performance set uses seventeen archived
ReachSafety tasks from SV-Benchmarks f3feef51, their YAML data models and
the unreach-call property, plus uthash_SFH_test9-2.i with unlimited k steps.
Every case retained its expected verdict. Combined CPU across all eighteen
was 1736.12 seconds on main and 1737.84 with the change, a 0.10% increase.
The largest archive memory increase was 4%.

The imported key and framebuffer fixtures used their own RUN flags.
Two pairs reversed build order on CPU 34. Wall seconds and reported peak
MB are listed in matching run order.

| Fixture | Main wall s | Change wall s | Main MB | Change MB |
| --- | ---: | ---: | ---: | ---: |
| 26_exStbKey, pair 1 | 3.71 | 3.71 | 233 | 233 |
| 26_exStbKey, pair 2 | 3.81 | 3.81 | 233 | 233 |
| 27_exStbFb, pair 1 | 139.75 | 143.45 | 979 | 982 |
| 27_exStbFb, pair 2 | 141.45 | 139.14 | 983 | 979 |
| uthash, one pair | 108.21 | 98.30 | 499 | 508 |

Key and framebuffer returned FAILED on both builds; uthash returned
SUCCESSFUL. Framebuffer's median wall time increased 0.5%. Uthash improved
9.2% in this pair, with a 1.8% memory increase.

The one-pass archive screen showed increases on two neural tasks and
Fermat. Extra comparisons gave the following CPU seconds. The individual
runs retain the variation visible on this shared machine.

| Task and run | Main CPU s | Change CPU s |
| --- | ---: | ---: |
| log_5, archive | 118.27 | 124.19 |
| log_5, repeat 1 | 118.25 | 115.22 |
| log_5, repeat 2 | 119.13 | 119.49 |
| softmax_7, archive | 116.57 | 130.54 |
| softmax_7, repeat 1 | 120.70 | 115.43 |
| softmax_7, repeat 2 | 121.53 | 122.75 |
| Fermat, archive | 127.57 | 135.54 |
| Fermat, repeat | 144.07 | 133.98 |

Across the three final-implementation samples, median log_5 CPU increased
1.0% and median softmax_7 CPU increased 1.7%. The single-pass 12% softmax
increase did not recur in the two additional comparisons.

The full Vereda suite completed 1521 configurations with zero failures
and one existing skip. The imported sample selected 934 configurations,
with zero failures and 490 existing skips. The reduced positive C test
fails on main with both data models and passes with this change. Its twin stores a pointer to the asserted
local through the joined stream, so the bodyless writer may clear it, and
fails on both data models. Dropping any one branch of the array walk
leaves the twin failing (the local reaches the writer by another route),
so the memory-stage unit test guards the walk: each of the four mutants
(stored array, choice arm, fill value, unexplained fallback) fails it,
and it passes all twelve width/shape combinations unmutated.

Follow-up issues: #409.
