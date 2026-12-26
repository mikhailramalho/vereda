# Concrete prefixes of nested writers

A symbolic visit for every row of a concrete array introduces a fresh
index even when each store would fold. Deciding by row length alone
made otherwise identical 256 and 257 element rows behave differently.

Use the ordinary exact extension admission in the incremental walker.
For a deterministic nested writer with a resumable transfer, run the
scheduled visits normally and meter the stores from the first visit.
Try the remaining transfer on the current arrivals if growth, new
symbols, a symbolic exit, pending claims or an ordinary cut intervene.
The remaining transfer starts at the next absolute iteration. A failed
attempt leaves normal unrolling and checkpointing available. Writers
requiring entry-specific proofs, reductions and filtered updates keep
their original summary path.

A long concrete prefix can itself be expensive to flush. For constant
trip counts, use the retained-size samples already taken at extended
headers. Charge setup against available space and exclude it from
growth per visit. Compare projected growth with space left in the
local, shared and enclosing storage allowances using wide products.
The enclosing loop may still be on its first visit, so the estimate
can be conservative. It only chooses when to try an exact suffix.
No estimate limits the path or proves a check.

## Release measurements against f4216d2b6

The following are medians of five LP64 runs with unreach-call in
milliseconds of verifier time.

| Writer | Previous | Prefix and suffix |
| --- | ---: | ---: |
| 1000 rows of 4 | 49 | 54 |
| Rows of 256 and 257 in one program | 15 | 20 |
| Mixed update with a violation | 13 | 20 |
| Two rows of 8192 | 12 | 13 |
| Two rows of 1000000 | 12 | 12 |

The two long cases retained 41 MB peak. Projecting only within the
inner loop cost 367 ms and 95 MB at 8192. In separate runs 256 and
257 both took 16 ms, 1023 and 1024 both took 12 ms. Disabling the
fold budget and using a fixed unwind preserved the previous verdicts.
The nested writer reproducer proved at bound one on both widths.

In-place increments switch from constant to symbolic values at index
17. The proof checks both sides of the transition and the last cell.
The violating twin records input 42, which reaches the same target
under native UBSan replay. Moving the target inside the loop to index
5 or 299 also produced witnesses with input 42 on both widths.

Follow-up issues: none.
