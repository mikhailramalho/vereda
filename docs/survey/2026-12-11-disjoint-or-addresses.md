# Independently checked disjoint OR addresses (#1540)

LLVM InstCombine turns an aligned global address plus a bounded offset into
`or disjoint`. The encoder previously emitted `bvor`; `Memory::directBase`
recognizes addition and subtraction, so these addresses reached the scan of
exposed-object ranges. Main's eight-read bndU formula contained eight `bvor`
operations and 48 each of `bvsub` and `bvule`. The prepared IR confirms
`or disjoint` for the address additions.

The encoder now reads a flagged integer OR as addition only when LLVM's
known-bits analysis of its two operands independently establishes that every
bit is zero in at least one operand. For bit vectors with no jointly set bit,
OR and modular addition are identical, including the complete integer address.
This preserves exactly the pointer set of the existing conversion. The
ordinary conversion still checks object existence, bounds and uniqueness;
there is no change to the memory implementation or its range-test fallback.
An unproved or unflagged OR retains the old encoding. In particular, the flag
alone cannot authorize the rewrite when its claim is false. No object-count,
read-count or time threshold selects behavior.

The known-bits proof is deliberately sufficient rather than necessary. An
opaque operand whose zero bits cannot be established retains its range test.
This uses existing LLVM analysis and existing pointer folding, without a new
pointer mechanism. Boolean OR keeps its existing encoding.

## Measurements

Generated probes use four globals and the issue's eight and sixteen reads.
Values below are
main / patched, in seconds and peak resident KiB from GNU time (including
the frontend). This shared host also had build activity, so timings are guides.
Every verdict agrees. Unlike the issue's reported timeout, both sixteen-read
proofs completed on this host.

| Probe, reads | Walk seconds | Solve seconds | Peak KiB | Verdict |
| --- | --- | --- | --- | --- |
| bnd, 8 | 0.008 / 0.002 | 0.076 / 0.012 | 48136 / 48360 | FAILED |
| bnd, 16 | 0.005 / 0.002 | 0.086 / 0.022 | 51868 / 48488 | FAILED |
| bndU, 8 | 0.028 / 0.019 | 19.667 / 0.477 | 109452 / 48360 | SUCCESSFUL |
| bndU, 16 | 0.029 / 0.007 | 42.689 / 0.756 | 154268 / 54268 | SUCCESSFUL |
| band, 8 | 0.003 / 0.003 | 0.046 / 0.024 | 47844 / 47836 | FAILED |
| band, 16 | 0.004 / 0.010 | 0.079 / 0.020 | 51484 / 47776 | FAILED |
| bandU, 8 | 0.024 / 0.003 | 17.429 / 0.093 | 101436 / 47836 | SUCCESSFUL |
| bandU, 16 | 0.014 / 0.009 | 32.017 / 0.582 | 142996 / 53640 | SUCCESSFUL |
| sub, 8 | 0.007 / 0.008 | 0.028 / 0.015 | 48360 / 48424 | FAILED |
| sub, 16 | 0.002 / 0.002 | 0.049 / 0.028 | 48424 / 48360 | FAILED |
| subU, 8 | 0.010 / 0.007 | 0.194 / 0.168 | 49240 / 48408 | SUCCESSFUL |
| subU, 16 | 0.012 / 0.006 | 0.828 / 0.646 | 61892 / 56392 | SUCCESSFUL |

The patched eight-read bndU formula has no `bvor`, `bvsub`, or `bvule`.
The overlapping-OR regression retains one of each, demonstrating the range
fallback. Subtraction controls show no observed slowdown.

## Regressions

`inttoptr_or_bnd` and `inttoptr_or_band` prove a bounded read returns an array
member; their `_fail` twins assert that the read always returns element zero,
which it can miss. The
`inttoptr_or_overlap` pair ORs bit 2 into an address already containing that
bit: OR must preserve element one rather than advance to element two. The
IR regression `inttoptr_or_wrong_disjoint` places that overlapping OR behind
an incorrect disjoint flag and must retain the failing assertion verdict.
All seven pass on main and the patched binary, taking less than a second
each individually on the patched binary.

All six C tests were compiled and executed with Clang address and undefined
behavior sanitizers, with five concrete nondeterministic choices each.
Successful executions exit zero; assertion failures reach a native
`reach_error` harness that exits 42. The bounded failing twins exercise both
outcomes across the concrete choices. Every result agrees, with no sanitizer
diagnostic. The deliberately
poison-producing IR test is a verifier regression, not a native C test.

Follow-up issues: none for this change; integer table selection, ite folding budgets, and shared pointer tables are #1541, #1542 and #1543.
