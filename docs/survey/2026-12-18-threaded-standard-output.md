# Threaded standard output

The SC walker can handle ignored-result `fwrite` and scalar `fprintf`
on a direct load of `stdout` or `stderr`. Checking every use of the stream
slot and its loaded pointers catches stores and escapes even in workers
the walker has yet to visit. Non-null comparisons from instrumentation
preserve the stream identity. A user-owned stream, an observed result or
a pointer argument to a conversion still prevents this summary.

For `fwrite`, a zero factor means no reads. Otherwise both factors must
be concrete and the product must fit the existing string read budget.
Checking by division avoids product wraparound. Shared input bytes,
including the constant format and its terminator for `fprintf`, get SC
read events. Private inputs use the ordinary access checks.

## Results

All 18 ILP32 property pairs in #2150 ran with incremental BMC and
k-induction selected. Thread detection selects bounded SC exploration.
At 49f5132a5 all 18 stopped at `fwrite`. With the summary all 18 stop
at `__isoc99_sscanf` when parsing command-line arguments into shared
thread counts. All verdicts remain UNKNOWN. Summed verifier times for
one run were 3.07 s before and 2.67 s after.

The race twins write either the last byte of a four-byte output or the
byte immediately after it. Only the former reports a data race. The
memory safety case exercises instrumented stream loads and the escape
case passes the address of the stream slot to a worker. All four ran
under ASan and UBSan at both widths without diagnostics. The race verdict
comes from the SC checker.

Follow-up issues: #2150
