# Spend the global pointer slot work budget on possible addresses

On 105a88515, a GEP with 63 or 64 possible pointer offsets yields the
complete table prefix. At 65, both an indexed GEP and a union of smaller
sets could cause slot analysis to return unknown. Each global used a
worklist entry even though no expression remained to expand.

The induction traversal now validates global addresses on discovery and
inserts them directly in the ordered set shared by all calls. Intermediate
(value, offset) pairs still have their 256-entry worklist. We allow up to
the same number of terminal slots across calls and can spend that budget
on a single GEP. The walker reads each slot separately and checks that
the complete write plan leaves it stable, so we retain a limit on distinct
slots. An unresolved arm, out-of-bounds slot or exhausted budget still
discards the whole result. Andersen keeps its separate 64-fact precision
limit and the integer expression visit budget is unchanged.

## Measurements

An unbounded loop writes through a nondeterministically indexed table.
Only the first N entries are selectable. The next one points to a second
array checked at a fresh index in each iteration. On 32-bit input with a
one-step limit, the N=64 case already proved. At 65, 128 and 256, main
returned UNKNOWN and the change proved the assertion. At 257 both return
UNKNOWN. The direct test also covers the cost of traversing multiple
GEPs. A chain that previously required 257 pairs can now finish with 193
intermediate pairs and 64 final slots. An extra level still exhausts the
intermediate budget.

On the 65-entry safe fixture at a two-step limit, main gave UNKNOWN in
70 ms at 32 bits and 49 ms at 64 bits with 51 and 47 MB peak. The patched
build proved at one in 12 and 29 ms with 39 MB peak on both. Moving the
alias into the final selectable slot still gives a real failure at two
on both widths. These are local synthetic controls. Enumerating more
slots can cost additional work even if another analysis could prove the
same property.

The focused suite passed 212 tests and skipped seven. The direct test
also passed after adding explicit worklist exhaustion controls.

Follow-up issues: none.
