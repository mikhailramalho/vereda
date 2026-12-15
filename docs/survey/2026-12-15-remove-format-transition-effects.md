# Removing formatted-I/O transition effects

Issue #1911 deletes `printfWrites`, `scanfWrites`, `printfEffects`,
`scanfEffects`, the scanf string-target coverage refusal, and the walker
branches that used those flags for transition admission and external havoc.
The format parsers and their only-used include go too. No option or C++ unit
test depended exclusively on them. Ordinary BMC call handling and
`models/*.c` are unchanged.

The header write collector also loses its constant-format exception that
excluded variadic pointer arguments. Opaque calls now contribute all pointer
arguments uniformly. Safety transitions already use the shared header state
from #1798 and #1813; the bounded termination-tail collector now handles these
declarations as ordinary external calls. No replacement recognition or limits
were added.

Two regression proofs are lost, in both ILP32 and LP64: four runs total.
`kinduction_scanf_string_safe` and `printf_n_symbolic_digits` prove SUCCESSFUL
on main and give UNKNOWN after deletion. Both files are now FUTURE with
UNKNOWN recorded; their SUCCESSFUL expectations remain. The other 23 relevant
test files keep their verdicts. Native 64-bit ASan/UBSan runs agree with both tests' safety expectations.

The general mechanism was checked before accepting these losses. Its opaque
call closure permits passed addresses to be retained and later mutated; the
declarations supply no capture/write contract for the variadic operands.
A small sound correction that recovers these proofs was not identified.
General model effects expressed as ordinary IR writes and capture contracts,
then ordinary range/invariant discovery, would expose the facts needed by the
shared header analysis without another format-specific transition summary.

The SV-Benchmarks sample contains 40 distinct tasks selected by grepping for
actual formatted-I/O calls and loops, shuffling with seed 1911, and sampling
across directories with task metadata. A termination property was preferred
when available; otherwise reachability was used. Both binaries used the XML's
incremental BMC and k-induction flags, the task's data model and property,
and a 60-second limit. Every row is unchanged:
6 SUCCESSFUL, 4 FAILED, 9 UNKNOWN, 21 timeouts. All ten definitive answers match
task metadata. Zero benchmark answers are lost; the ten retained answers are:

| Task | Both binaries |
| --- | --- |
| `aws-c-common/aws_priority_queue_top_harness_negated.yml` | FAILED |
| `argv-c/visit-vis_VisIt_dehex.yml` | SUCCESSFUL |
| `product-lines/email_spec8_product32.cil.yml` | SUCCESSFUL |
| `neural-networks/tanh_w8_r1_case_1_safe.c-amalgamation.yml` | SUCCESSFUL |
| `aws-c-common/aws_array_list_init_static_harness_negated.yml` | FAILED |
| `argv-c/visit-vis_VisIt_enhex.yml` | SUCCESSFUL |
| `product-lines/elevator_spec9_product30.cil.yml` | SUCCESSFUL |
| `aws-c-common/aws_ring_buffer_clean_up_harness_negated.yml` | FAILED |
| `seq-pthread/cs_stack-2.yml` | FAILED |
| `argv-c/visit-vis_VisIt_dehex_tract.yml` | SUCCESSFUL |

`ctest -L vereda` passes, with the two tests above marked FUTURE.

Follow-up issues: #1922.
