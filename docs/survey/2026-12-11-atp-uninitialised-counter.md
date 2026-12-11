# The realtek atp no-overflow FALSE comes from an uninitialised local (#1514)

Under `--incremental-bmc`, Vereda answers FALSE(no-overflow) on
`ldv-consumption/32_7a_cilled_linux-3.8-rc1-32_7a-drivers--net--ethernet--realtek--atp.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out`,
labelled true, at `num_tx_since_rx = num_tx_since_rx + 1` (.i line 5488).

In this preprocessed input, `num_tx_since_rx` is an automatic `int` declared
without an initialiser in `atp_interrupt` (line 5392), not a static: the
`static` there is the function's. Nothing stores to it before the add except a
receive branch the trace skips. Vereda gives an uninitialised scalar local one
nondet value (`src/ir/load.cpp`), so the counter may start at INT_MAX, and one
increment in the first interrupt overflows at bound 1. The trace: module init
returns 0, the harness picks the interrupt handler, `boguscount` goes 15 to 14,
`read_nibble` gives status 16, so the receive test (`status & 32`) is false and
the transmit and retransmit tests are true; `lp->re_tx` stays under 15, and line
5488 adds 1 to INT_MAX.

No loop summary, havocked static or aliasing write is involved; the
verifier does what its model of uninitialised locals says. Starting such locals
at zero would hide real failures elsewhere, so nothing changes in Vereda. The
read is undefined in C (an indeterminate automatic), so the trace is no proof
of a defined overflowing run either; the conflict is between the task's true
label and its own source. ESBMC's SV-COMP 2027 run timed out on this task at
900 s, so it gives no second opinion.

With `--k-induction` the task gives no answer in 300 s (still walking bound
9); without it, FALSE in 4 to 6 s.

Of #1514's other tasks, who-2 was fixed by #1515; comm_3args_ok is still open.
Writing a violation witness for an overflow is #1088.
