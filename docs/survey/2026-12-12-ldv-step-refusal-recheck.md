# Rechecking the two LDV step refusals in #1594

The 32_1 Linux 3.4 YAMLs for paride--kbic and vmw_balloon both specify
LP64 and expected-true unreach-call. Runs used the named preprocessed C
input, the unreach-call property, incremental BMC and k-induction. The
supplied comparison executable identifies itself as bd20445e. The tested
worktree is 9a142939f and already includes the finite-choice link closure
from 0b894cef3. These revisions differ beyond #1594.

| Task | First obstacle on bd20445e | First obstacle on 9a142939f |
|---|---|---|
| kbic | Inductive step refuses allocation in the loop or its calls | Step identifies the allocation as kbic_log_adapter's mode_string |
| vmw_balloon | Base walk returns UNKNOWN on inline asm that may write memory in vmballoon_send_start, line 2739 | Step at k = 1 holds, then vmballoon_pop's .pn1 has an unknown object or offset in its seed |

At the 120-second deadline, kbic was solving bound 3 on both revisions.
The worktree last started bound 13 on vmw_balloon.

## Why the two refusals stand

Kbic initializes six pointer-sized slots. An LP64 pointer load of eight
bytes fits in the 48-byte allocation only at the six scaled indices 0
through 5. The separate signed int load from byte 12 of the adapter is
extended and multiplied by eight. The protocol descriptors contain a
maximum mode count of six, but neither logging wrapper compares the field
with that count. The harness passes each wrapper a local adapter pointer
without initializing the pointer or restricting its mode. In the logger,
the index load and the indexed pointer load are in straight-line code.
The reported interval candidates cover the two protocol-state phis and
block-loop counters. None constrains this field. Inferring the range from
the dereference itself would assume the very bound needed for admission.

For vmw_balloon the load before the loop supplies the initial complete
pointer. The step already expands finite choices of complete object/offset
pairs and follows each known in-bounds link. The diagnostic distinguishes
a seed failure from a value read during traversal. A proof here would
have to establish the possible initial values of the list head in the
calling state, close them under successor loads, and prove that loop
effects preserve the link domain. A fixed successor displacement alone
provides no domain for the seed. See the [earlier closure analysis](2026-12-12-ldv-local-index-link-closures.md).

## Paired 60-second comparison

The cohort contains the two target YAMLs and 40 additional YAMLs drawn with
random.Random(1594).sample from the filename-sorted, expected-true unreach-call
YAMLs in ldv-linux-3.4-simple after excluding the two targets. Each binary
ran with the YAML input and data model. The deadline includes compilation.
At most two measured verifier invocations ran together. The early rows
overlapped the regression suite. Timing differences include other changes
between bd20445e and 9a142939f.

| Supplied binary | Worktree | Tasks |
|---|---|---:|
| SUCCESSFUL | SUCCESSFUL | 15 |
| TIME | SUCCESSFUL | 1 |
| TIME | TIME | 25 |
| UNKNOWN | TIME | 1 |

0 baseline answers lost. Across 15 common definitive answers, summed wall time was 3.58 s on bd20445e and 3.16 s on 9a142939f. The first refusal or terminal UNKNOWN diagnostic differed on 7 tasks (including a diagnostic appearing or disappearing). TIME denotes expiry of the deadline.

Follow-up issues: #1594 stays open for an access-site mode bound across adapter callbacks, if the harness supplies one, and for proving the possible initial list-head pointers and their preservation across balloon updates.
