# Share a constant-index read across a memory join

In #2728 the base case reads a two-byte field, writes other fields on
both sides of a branch, then reads the same two bytes again. The first
read and the second feed the same arithmetic. The SMT dumps immediately
before and after #2685 differ only in two definitions. Each signed
division changes from 32 bits to 18 bits with a sign extension. The
products remain 32 bits. Both formulas ask the solver to rediscover that
the two dividends are equal.

The constant-index read already skips disjoint stores in each arm. When
both arms reach the same array, even an unsuccessful attempt to fold the
rest of the read has proved the outer choice irrelevant at this index.
Keep the common array for the fallback select. An intervening symbolic
store that may alias the requested index remains in that array. This
preserves the narrower division and reduces the base dump from two
divisions and three products to one division and two products.

Release builds with Clang 23.1.6 and Bitwuzla 0.11.1 ran the SV-COMP
wrapper with ILP32, unreach-call, incremental BMC and k-induction.
User CPU seconds for `hardness_wrappers_wrapper_sp_file-123.i` include
the frontend. Limits applied only to the measurements.

| Version | User CPU seconds | Result |
| --- | ---: | --- |
| a5bfed565 before #2685 | 1.73 | TRUE |
| 2fc7c5190 with #2685 | >25 | No verdict |
| 2fc7c5190 with common array | 0.54 | TRUE |
| f355d3d0b | >60 | No verdict |
| f355d3d0b with common array | 0.47–0.49 | TRUE at k=1 in three runs |

The 40 slowest solved wrapper cases by CPU time in run 51737267461
remained TRUE in paired runs. Their aggregate user CPU time changed
from 171.09 to 167.02 seconds on a shared machine. The median ratio
was 0.992. The three largest increases had identical k=1 base dumps.

The other two suspects, `a_file-72` and `ap_file-72`, have byte-identical
k=1 base dumps across #2685 and both proved on each side using the FP
abstraction. On f355d3d0b both stopped after the first floating-point
interval pass at a 25-second CPU limit, with and without this patch.
Their base dumps are again unchanged. The separate investigation into
the loss of the base FP abstraction is #2726.

Follow-up issues: #2726
