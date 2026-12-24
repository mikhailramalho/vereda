# Objects in the lower half of the address space

The verify-rust-std project adds contracts to the pointer functions of Rust's
standard library. Those of `add`, `sub`, `offset` and their relatives compute
with addresses as signed integers: `(self as isize).checked_add(offset)` is an
overflow for an object that spans 2^63. Vereda may place an object there, so
harnesses fail that a program on the usual platforms cannot make fail.

This is not a pattern of Rust itself. The standard library's own debug check
in `add` uses the unsigned address, and the documented rule asks only that an
object does not wrap around the end of the address space. A text search of the
library of nightly 2026-11-23, without the CPU intrinsics, and of 110 other
crates found no checked signed arithmetic on an address. So the flag is for
these harnesses and stays off for other Rust programs.

`--user-addresses` asks that every object lies in the lower half of a 64-bit
address space. It is off by default and does nothing on a 32-bit target, where
Linux gives a program addresses above 2^31.

## What it assumes

Linux gives user programs addresses below 2^47 on x86-64, or 2^56 with
five-level paging, and below 2^48 or 2^52 on AArch64. Objects of the program
therefore never reach 2^63. The kernel, and other systems, may use the upper
half. There the flag is wrong: **it can hide a failure that needs an object at
a higher address**, and the help text says so.

It constrains objects only. An integer turned into a pointer may still have
any value.

## Soundness under the assumption

The flag lowers one bound, the last address an object may reach. Two sums that
depend on the space must follow it, or a program whose objects do not fit has
no placement at all, every path is impossible and a false assertion passes.
A first version missed this: three locals of 2^62 bytes gave
`VERIFICATION SUCCESSFUL`. Now the size check, which refuses static and stack
objects too large for the space, and the limit for deferred placements count
the lower half only. The result is `VERIFICATION UNKNOWN`. A heap block that
does not fit is the allocator returning null, as before. With
`--force-malloc-success` such a request is left out.

The bound is now set before the first global is placed, so it covers globals.

## Gain

Alone the flag proves no more harnesses: of 54 sampled from the Rust standard
library, 11 pass with it and the same 11 without it. The others also need work
that is not on main yet, among it the queries of `__VERIFIER_is_allocated` and
its companions. A build with all of it, run with 120 s and 8 GB per harness,
gives:

| Without the flag | With the flag | Harnesses |
| --- | --- | ---: |
| pass | pass | 27 |
| fail | pass | 14 |
| out of time or memory | pass | 12 |
| out of time | out of time | 1 |

None gets worse. Four of the 12 ran again without the flag for up to 900 s:
three failed on a contract's assertion and one ran out of memory. So at least
17 of the 26 gained harnesses fail without the assumption.

A narrower rule, that no object reaches or crosses 2^63 but may lie wholly
above it, passes 17 of the 26 and runs out of time on nine. It is not adopted.

Follow-up issues: none
