# Indirect calls guessed from every address-taken function (#1661)

BenchExec run 48914314107 (main at 0e33e20a1) gave two wrong FALSE answers
on driver tasks and an abort on a third.

## tsc2005: a reset callback ran a work handler

When an indirect call has no known target set, the IR lowering tries every
address-taken function whose signature `compatible()` accepts. That test
converts integers to pointers and back, so a call through `void (*)(_Bool)`
could run a `void (struct work_struct *)` handler with the pointer 1, and
the tsc2005 counterexample does exactly that. C17 6.5.2.2p9 makes a call
through a type that is not compatible with the function's undefined, so such
a target never runs in a defined execution. When the target is guessed from
all address-taken functions and the call has a prototype, the lowering now
requires the callee's IR type to equal the call's. A call without a
prototype (clang's `(...)` type) and an explicit target set keep the old
test, since there the conversion has other evidence.
`tests/vereda/fnptr_reset.c` is the safe shape (main says FAILED, now
SUCCESSFUL); `fnptr_reset_false.c` keeps a matching handler reachable.
tsc2005 now times out at 120 s instead of answering FALSE.

## Answers it changes

On 35 seeded ldv-linux-4.2-rc1 unreach-call tasks, the five ldv-consumption
no-overflow tasks and tsc2005 (60 s), no verdict changed; 38 of the 41 time
out with both binaries. On the 24 driver tasks the nightly answered FALSE
correctly in under 30 s, 23 still do. The other, nfnetlink_log, now times
out: main's counterexample ran `nfulnl_instance_free_rcu(struct rcu_head *)`
through the timer callback `void (*)(unsigned long)`, a call that cannot
happen, so that FALSE had no valid justification although the task is
false.

## si4713

The abort on m0_drivers-media-radio-si4713-i2c came from the pointer-load
join that #1633 fixed; current main answers FALSE_REACH in 11 s.
`tests/vereda/guarded_pointer_slot_load_false.c` adds the failing twin of
that fix's test, sharing its program through a header.

## atp: indeterminate harness values

The no-overflow counterexample on
32_7a_cilled_linux-3.8-rc1-32_7a-drivers--net--ethernet--realtek--atp is not
a modelling error. Main first overflows `num_tx_since_rx + 1` in
`atp_interrupt`, a local the CIL output declares without the driver's
`static` and never initialises. With it initialised, the overflow moves to
`length + 1` in `write_packet`: the harness passes `var_group2`, a
`struct sk_buff *` local it never assigns, so `skb->len` may be 0x7FFFFFFF
and `length = max(60, skb->len)` is INT_MAX. Both read indeterminate values,
which SV-COMP treats as nondeterministic, so the counterexample holds under
those rules; the expected verdict assumes values the harness does not give.
ESBMC times out on the task.

Follow-up issues: #1661 (the atp label, to report to sv-benchmarks only after a decision).
