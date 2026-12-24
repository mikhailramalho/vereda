# Objects in the lower half of the address space

Contracts of Rust's pointer arithmetic compute with addresses as signed
integers: `(self as isize).checked_add(offset)` is an overflow for an object
that spans 2^63. Vereda may place an object there, so harnesses fail that a
real program cannot make fail.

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
library, 11 pass with it and the same 11 without it. The harnesses it is meant
for also need the queries of `__VERIFIER_is_allocated` and its companions. In
an earlier build that had those queries and the inbounds check, 24 of the 54
passed without the flag and 44 with it. That build still had the fault
described above, so the 44 needs another run once the queries land.

Follow-up issues: none
