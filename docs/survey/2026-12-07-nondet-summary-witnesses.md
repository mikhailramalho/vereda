# Array-loop summaries with nondet values under a witness (#577)

`Walk::summarise` refused a summary that has nondet values whenever a
witness was asked for (`found->nondet && opts.witness`), so such loops were
unrolled, often until the bound ran out. The summary itself was already
exact: each nondet call site in the summarised iteration reads a per-call
array at the symbolic index. What it lacked was a way for the witness to
give each call's value at each iteration.

The refusal is gone. The walker records, in the `Trace`, the range of steps
walked at the symbolic index with that index, the trip count and the entry
guard. The witness writer replays the range for iterations 0, 1, ... up to
the model's trip count, replacing the index by the concrete iteration in
each guard and returned value (`Model::atIteration`), and stops at the
violation. A step whose guard, trip count or value cannot be recovered
loses only its waypoint, with a note on standard error; the summary and the
verdict stay. While such ranges exist the walk tables are kept until the
witness is written. The writer still reads only the Trace and the model.

Six tests at both widths (distinct values per iteration, two calls at one
macro location, conditional calls, a violation inside the summarised loop,
a value the writer cannot represent, and a safe case) give UNKNOWN on main
and the right verdict now. Their witnesses parse as format 2.0 and give the
same values and target as unrolling with `--no-summarize-array-loops`.

`vereda.py --property-file` does not turn witnesses on in this checkout, so
the change matters only with `--witness`.

## Measurements

Eight array tasks with `--witness`, 60 s, two runs per binary in opposite
orders: no verdict changed. array-examples/standard_copy1_ground-1 drops
from 2.1 s and 505 MiB to 0.14 s and 47 MiB. The two tasks the issue names,
copysome1-1 and array_ptr_single_elem_init-2, keep their cost: their loops
have several stores, which summaries do not take yet.

Writing a witness takes time and space proportional to the iteration count
it replays; there is no cutoff.
