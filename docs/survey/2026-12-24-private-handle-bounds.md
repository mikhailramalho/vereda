# Private pthread handle writes under valid-memsafety

In the ILP32 pthread tasks reorder_2-2, reorder_5-2 and twostage_3-2,
the first command-line count can be 1073741824 and the second can be 1.
Both fit a positive int. A native Clang 23 probe at -m32 -O0 parsing
the first count with sscanf reported sizeof(pthread_t) as 4 and the VLA
size as zero. The same probe with count 1 reported four bytes for the
array. The probe never wrote through the wrapped allocation.

The allocation model from #1927 gives the oversized object zero bytes.
The violation occurs when pthread_create attempts to write its first
handle. With the count restricted to one for the write, an unused
wrapped array does not cause a failure.

## Check before the spawn

The SC walker first tries to prove handle storage valid. An unresolved
private bounds check used to reach the schedule admission audit, which
discarded the ordinary bounds claim with the entire encoding. The walker
now emits that claim before creating the worker under valid-memsafety.
Only paths without the bounds violation may spawn or continue. The solver
still needs a feasible violation under the full SC constraints. Alignment
and start-routine validation retain the original attempted-call guard.
Private readability is still required on continuing paths. Shared handle
writes retain their existing event and lifetime checks.

## Results

With incremental BMC and k-induction at 32 bits, main afaba9eb4 reports
UNKNOWN for all three programs. Each failure is at index zero in the
first pthread_create, line 53 in both reorder programs and line 111 in
twostage. Restricting the inputs to the two concrete counts above gives
the same results. The diagnostic identifies the bounds violation. The
wrapper still cannot emit a reach_error witness for this property.

The regression cases cover both pointer widths, including a guarded
access, a one-past pointer, and the independent alignment and unresolved
worker checks. The alignment control exercises the SC walker directly.
With k-induction enabled, the pre-existing thread-modular proof can
discharge that in-bounds example before SC admission.

Follow-up issues: none
