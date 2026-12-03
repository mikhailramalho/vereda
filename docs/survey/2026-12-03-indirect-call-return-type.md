# Indirect calls and the return type (#775)

`compatible()` in `src/ir/load.cpp` decides which address-taken functions an
indirect call may run. It followed CBMC's `function_is_type_compatible`, which
ignores the return type of a call whose result is unused, so a
`void (*)(struct cmd *)` call through an uninitialised pointer could run
`int probe(void *)`. That gave a wrong FALSE_REACH on
`ldv-linux-3.4-simple/43_1a_..._sym53c500_cs` at bound 1. Through a pointer,
the call and its target must now agree on whether they return void. Direct
calls, and the check that decides whether a C library model can stand for a
program's declaration, keep the old rule.

Checked on 287 unreach-call LDV tasks whose sources call through a pointer
(320 LDV task files chosen at random from sv-benchmarks main of 2 Dec,
excluding `-todo`, plus the sym53c500_cs task; `--incremental-bmc`, 60 s,
8 GB), with main b52b9a5b against the change on 201636a3:

| verdict | main | change |
|---|---|---|
| TRUE, right | 1 | 1 |
| FALSE_REACH, wrong | 1 | 0 |
| TIMEOUT | 258 | 255 |
| UNKNOWN | 27 | 31 |

sym53c500_cs went from the wrong FALSE to a timeout. Five tasks went from
TIMEOUT to UNKNOWN (they now reach unsupported inline asm within the limit)
and one from UNKNOWN to TIMEOUT: on
`ldv-challenges/linux-3.14_complex_emg_linux-alloc-spinlock_drivers-net-ethernet-renesas-sh_eth`
the incremental solver no longer finishes bound 2, which main solves in
4.6 s. With `--unwind 2` both solve it in 1.2 s with the same formula size,
so it is solver behaviour rather than a larger formula. Neither verdict
scores. No task gave a new wrong verdict.

The Vereda suite and the 120 imported tests whose sources call through a
pointer pass unchanged.
