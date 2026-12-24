# Exec and spawn array suffixes

In run [51510907550](https://github.com/mikhailramalho/vereda/actions/runs/51510907550)
the two Goblint nohup programs reached `execvp` with an argument array at
`argv + rpl_optind`. The previous walk required a constant object, size
and offset. Even when a branch limited argc or a fixed array supplied
a hard bound, the walker refused the read if either length or start varied.

For a known non-null object, compute the bytes remaining at the entry
pointer, taking zero when the offset is past the end. Use the unsigned
range of that difference or the largest size less the smallest offset,
saturating at zero. The runtime already constrains argc to be positive.
Adding that constraint to a local copy of the path facts lets a signed
upper bound on argc also limit the unsigned array size.

The upper bound only limits expansion. Each read checks the pointer
slot before narrowing the guard to executions where it fits. The first
missing slot therefore still produces a bounds check. The load and
initialization check require a complete slot. A null entry stops the
subsequent reads on exactly that path. Linux null arrays still pass
through as empty.

## Measurements

On main `afaba9eb4` all four new test programs returned UNKNOWN at both
widths. With the change a bounded main argv and a suffix with a null
entry before an unread string prove safe. A heap array missing its
terminator on one branch and an envp starting one past the array on
one branch both fail the expected bounds checks. The suffix also passes
with uninitialized reads enabled.

A trial asking the solver to rule out suffixes beyond MaxStringRead
cost about 54 seconds and 1.6 GB per nohup run compared with about 35
seconds and 1.2 GB on main. The final implementation uses range facts
without introducing another solver query.

Both `instrumented_nohup_comb.i` and `instrumented_interval_nohup_comb.i`
retain UNKNOWN under the nightly 64-bit valid-memsafety command. Neither
supplies a sufficient bound on the remaining argument count. Passing an
unconstrained runtime array still requires a proof for the unmodeled
tail beyond the individually materialized arguments. The existing
`exec_main_argv_unknown` control remains unchanged.

The focused suite had 82 passes without skips. A broader selection of
string, array search, argument, spawn and scanf cases had 330 passes
and two existing skips. The final nohup times were 34.87 to 35.51
seconds and 34.97 to 35.11 seconds for the interval variant. Both
builds peaked at about 1.2 GB.

Follow-up issues: #632.
