# Share opaque-call provenance in reachability

One opaque call can write the same provenance choice into many objects.
The next call used to distribute every target guard over each path through
the array summaries, including deferred copies. Carry one edge per choice
through those summaries and expand it when the source objects are known.
The destination guard factors out of the disjunction of source guards.

For a destination with outgoing edges we keep the direct edges. Sharing
an intermediate node on a cycle could change the incoming guards used in
the strongly connected component. Only sinks share an intermediate node.
These nodes live above the 32-bit object space and cannot become write
targets. Exact leak queries and prefix collection retain their old paths.

## Measurements

Compared with 4873ac35f on the LP64 linux-4.2-rc1 sgi-gru task using
vereda-wrapper.py with unreach-call, incremental BMC, k-induction,
--k-step 2 and --max-k-step 3. Instrumented builds visited 76 opaque
calls with identical per-call counts of roots, held objects and write
targets. The root and graph construction stages added 5,682,205 terms
before and 1,400,861 after. At entry to the last call the retained term
count decreased from 17,083,538 to 5,536,112.

With instrumentation removed, at the first solver query in the k=3 base
walk, process RSS decreased from 2,954 to 1,405 MiB. Elapsed time to that
query was 115.8 and 91.8 seconds respectively in one paired run. Running
through the query still exhausted the 8 GiB address-space limit in both
instrumented runs. There is no new verdict. A separate stv090x comparison
on top of #2554 showed no material change.

All 337 focused tests matching opaque, external, havoc, copy_source or
provenance passed. The native regression checks all 16 guard combinations
for two sources and direct and indirect paths on both pointer widths.

Follow-up issues: none
