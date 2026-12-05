# Sharing compound guard spine scans

#972 reports a residual ps3 cost after #960 restored the overflow answer
lost in [the SV-COMP run][run].
The matched box comparison reproduces it: before #851 (26a0dec7), ps3
takes 6.39 s CPU; at landed #960 (197dabf7), 7.95 s. ps4 is unchanged.

A direct bisect would rediscover the timeout #960 already fixed. Carrying
only its three-line product-range case through the history avoids that
mask. Adding the range case before #851 has no measured cost; adding #851
to that control also has none. The major remaining jump is #923 alone:
25febe36 plus the range case takes 6.91 s, and #923 plus the same case
takes 8.27 s. Each comparison uses three paired runs on the box.

#923 makes `settles` search a guard's bounded conjunction spine for the
whole condition and then each child of a compound condition. Its ps3 walk
grows from 5.050 to 6.271 s while solving stays 1.169/1.172 s. An observer
counts 115.8 million spine steps for compound settling. The fix matches
the whole condition and both children in one walk, preserving each first
match, whole-condition priority, the lookup bound, negation and unknowns.
It adds no cache and changes no path facts.

Current main 6fc617b5 and product commit 47b3f7da were built Release with
the same LLVM 23 and measured with `box/perf`, three paired runs, one pair
on performance cores 0/1, alternating core assignment, 60 s CPU and
6144 MiB per process. These are median CPU seconds, with min/max ranges:

| Task | Main | Single pass | Verdict, both |
|---|---|---|---|
| ps3 no-overflow | 8.02 (7.96-8.46) | 7.38 (7.25-7.75) | FALSE_OVERFLOW |
| ps4 no-overflow | 21.00 (20.97-21.10) | 20.82 (20.73-21.11) | FALSE_OVERFLOW |
| md-cluster, unreach-call | 4.59 (4.58-4.62) | 4.57 (4.55-4.59) | FALSE_REACH |

The ps3 improvement is about 8%; the other spreads overlap. The kernel
control retains #923's required fold. Its fixture is absent from the box's
sparse checkout, so both revisions receive one canonical raw module
compiled from the shared SV input with the frontend's flags. No shared
benchmark files were changed. ps3/ps4 source, YAML and property blobs
match the action's 55691fce benchmark revision.

The six focused term units pass, as do 2159 own configurations (four
existing skips) and 52 active imported guard tests. New unit cases cover
deep facts, missing children, negated conditions and the lookup boundary.
All 513 incremental ps3 SMT dumps match main byte for byte, with identical
check/symbol counts and FALSE_OVERFLOW at bound 1025.

Follow-up issues: #972 stays open for the remaining pre-#851 timing and
earlier RSS difference; this change does not claim complete restoration.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
