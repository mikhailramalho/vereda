# Fresh allocations and historical pointers in induction (#1440)

The refusal in the original survey predates #1798. The write set now
records allocation sites through calls. At an arbitrary header the memory
model reserves summary identities for earlier generations. Each successful
malloc in the step gets a new table entry beyond those identities and
beyond every preceding allocation in the walk. The symbolic header pointer
can choose among the old tags. Giving the new object an unconstrained
symbolic ID would allow it to collide with them.

A summary identity cannot distinguish two live objects from the same site.
Before using one, the step must show that the path requiring it is
unreachable. This includes hypothesis iterations. An LLVM scalar pointer
select was checking both alternatives before selection. Like a phi, it
only forwards a complete term. The encoder uses an if-then-else for select
and forwards the operand of freeze. Both preserve the tag, so the check
can wait for a use that observes it. No load, comparison, conversion,
store or call gains an exemption.

The new select and freeze regression previously gave UNKNOWN at bound
three and now proves at one. In its failing counterpart iteration six
reads the preceding allocation. The step remains inconclusive due to
history and the base case reports the violation.

## Replaying the seven tasks

I reconstructed the Arrays sample with Python random.Random(1383).sample
of 60 from the 258 TIMEOUT or OUT OF MEMORY entries in XML order in
run 48519044651, artifact results-ReachSafety-Arrays. The five tasks below
allocate in the loop through safe_malloc. The two Memory names come from
the [freshness survey](2026-12-11-kinduction-heap-freshness.md).

Both 9fdca4d2b and this change ran SV-Benchmarks eb5dbd4c217 with the
YAML data model, unreach-call for Arrays and no-overflow for Memory,
--incremental-bmc --k-induction and a 30 s wall limit per task.
The first outcome and final result agreed across builds.

| Task | First outcome | Result |
| --- | --- | --- |
| array-memsafety-realloc/array-realloc-2 | No overflow check after IR preparation | TRUE |
| list-ext-properties/test-0504_1 | No overflow check after IR preparation | TRUE |
| array-industry-pattern/array_ptr_single_elem_init-1 | Historical allocation at k=1 | Timeout |
| array-lopstr16/base_case | Historical allocation at k=1 | Timeout |
| array-lopstr16/break-1 | Historical allocation at k=1 | Timeout |
| array-lopstr16/flag_loopdep | Historical allocation at k=1 | Timeout |
| array-lopstr16/single_elem_safe | Historical allocation at k=1 | Timeout |

Thus neither Memory answer depends on induction. All five Arrays tasks
get past allocation and still need historical heap reasoning. Deferring
the check on a forwarded pointer gives no additional benchmark verdict.

Follow-up issues: #1734 (coverage of historical generations and links).
