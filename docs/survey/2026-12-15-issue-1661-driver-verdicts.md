# Issue #1661: three driver tasks rechecked on main

Recorded 2026-12-15.

Issue #1661 listed two wrong FALSE verdicts and one abort from an older BenchExec
run. All three were rerun on main (fffc0a1bf) with the BenchExec flags
(`--incremental-bmc --k-induction --property-file`, 64-bit) under a 120 s limit.

`ldv-linux-4.2-rc1/...tsc2005.ko-entry_point` (unreach-call, expected true): no
longer FALSE; main runs out of time without a verdict. Not a soundness problem.

`ldv-commit-tester/m0_drivers-media-radio-si4713-i2c-ko--111_1a--064368f-1`
(unreach-call, expected false): main answers FALSE in 8 s, the right verdict. The
abort is gone; it was fixed by earlier front-end and IR work and does not recur.

`ldv-consumption/32_7a_cilled_linux-3.8-rc1-...atp.ko-ldv_main0_sequence_infinite_withcheck_stateful`
(no-overflow, expected true): main still answers FALSE_OVERFLOW in 5 s, at line
5488, `num_tx_since_rx = num_tx_since_rx + 1;` in `atp_interrupt`. The trace is
real. `num_tx_since_rx` is a plain local (line 5392) that only the receive branch
sets to 0 (line 5444). On the first loop iteration with `status == 8` (bit 32 clear,
bit 8 set) control goes to the transmit branch (line 5455) and increments the
variable before anything has written it. Under SV-COMP's semantics an uninitialized
local holds any value, so with `INT_MAX`, the value in Vereda's trace, the addition
overflows. The task's label is wrong; Vereda's verdict is right. ESBMC times out on this task, so it gives
no contrary evidence. A native sanitizer run cannot pick the uninitialized value,
so it cannot confirm or refute the trace; the argument rests on the source.

No code change was needed.

Follow-up issues: none
