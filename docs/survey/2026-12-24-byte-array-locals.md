# Byte-array locals that hold one scalar

rustc declares each local as an array of bytes, `alloca [4 x i8]` for an `i32`.
Vereda gives a C scalar local that is read before it is written one unknown
value, and leaves the rest to SROA. An array of bytes instead was marked as
uninitialised memory, always, and the mark kept SROA from removing it. Every
Rust local then stayed an object in memory.

A local now has the type of its accesses when it is an array of bytes and each
access is a load or store of the whole array in one type. It then follows the
rule for scalars.

## Soundness

No access sees a part of the array, or sees it in a second type, and its
address goes nowhere else: any other use keeps the old treatment. So the bytes
can only be seen as one value of that type, and a local of that type gives the
same values. The type must fill its bytes: `i1` or `i24`, whose store leaves
bits unspecified, are excluded. A read on a path without a write gives one
unknown value, equal for each read, as for a C local, and `--ub-uninit-check`
still reports it. The rule holds for any IR, whatever compiler made it.

A local that rustc reads by its fields stays in memory, as before.

## Gain

Of 27 harnesses sampled from the Rust standard library, 6 pass with the change
and 5 without it: `check_align_of_val_raw_dangling_u64` ran for 120 s before and
now takes 4 s. Two harnesses that spend their time in the solver take the same
time as before, 17 to 21 s, with 276 objects instead of 289 and 274 instead of
290.

`nonzero_check_wrapping_abs_i64` timed out before and now fails. Its contract
calls `__VERIFIER_is_allocated` and `__VERIFIER_pointer_object`, which have no
body here and so give any value. A build with both defined passes it under
`--user-addresses`, and runs out of its 8 GB without that flag.

Follow-up issues: none
