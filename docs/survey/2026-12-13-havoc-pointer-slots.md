# Pointer slots and invariant candidates in safety induction

After merging #1800, the loop-header write analysis asks for all possible
global pointer slots before trying fixed offsets in other storage. It
refuses to identify a byval copy with the caller's storage on either path.
The walker still checks that writes leave each slot stable.

The first request for a pointer phi builds an Andersen graph for the
entry and its direct callees. It follows copies, loads, stores and field
offsets to suggest null and global addresses. A node exceeding 64 targets
or a graph exceeding one million bookkeeping steps yields no suggestions.
Missing edges never rule out aliases. Each proposed invariant must hold
at entry and survive the step.

A unit test follows two addresses through calls and loads into the same
loop phi and checks the candidates at both pointer widths. The Vereda
suite and three imported loaded-pointer tests had 6,091 passes and five
skips. The strengthened candidate assertion also passed separately.

## Seven cases flagged by the earlier benchmark job

One run per build with the same input and flags on the same core, with
alternating order, a 120-second timeout and an 8 GiB address-space limit.
Main uses the tree of 726f490b7. The numbers are local observations.

| Case | Main wall s | Branch wall s | Result on both |
| --- | ---: | ---: | --- |
| loaded_pointer | 0.66 | 0.67 | TRUE |
| loaded_pointer_param | 0.36 | 0.36 | TRUE |
| loaded_pointer_fail | 0.24 | 0.24 | FAILED |
| vector_member_fail | 0.15 | 0.16 | FAILED |
| kind_pointer_write_c_unchanged | 0.15 | 3.22 | UNKNOWN |
| heap_root_stored_fail | 0.15 | 4.24 | FAILED |
| store_through_top | 84.42 | timeout | UNKNOWN on main only |

The three loaded-pointer cases now finish in under a second. They
exercise slot enumeration and do not isolate the cost of the graph.
The unchanged and heap-root tests still use more memory, rising from
48 to 84 MiB and 47 to 88 MiB respectively. The last run hit the
120-second cutoff, so no CPU or memory comparison is available for it.

Follow-up issues: #1782, #15.
