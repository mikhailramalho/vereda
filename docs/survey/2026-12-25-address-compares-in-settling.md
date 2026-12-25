# Integer comparisons of addresses stay integer comparisons

`--property no-overflow` missed an overflow that needs a new heap block to
take a freed block's address (#2744). InstCombine rewrites
`icmp eq (ptrtoint b), (ptrtoint a)` as `icmp eq ptr b, a`, and the walker
compares pointers by object, so the two blocks never look equal.
`keepAddressCompares` hides the conversions from the first InstCombine run
and then removes its marks. IR dumps showed two ways around it.

## Causes

`settleOverflowChecks` runs InstCombine twice more, after the marks are gone.
This affects every function with an integer overflow check. By then
promoting globals to registers can also have brought together two addresses
that used to be apart, so keeping the first marks longer would not be enough.

The first run had a gap of its own, for every property. InstCombine replaces a
load by the value stored just before it. Only stored pointers read as
integers were replaced ahead of time, so an address stored and read back as an
integer was not marked, and its comparison was rewritten.

## Change

The marks are computed again around `settleOverflowChecks` when the module
flag `vereda.address-compares` is set. Without the flag the program compares
no two addresses as integers and no address is reused. Before marking, a load
takes the value stored earlier in its block, however far back, if that value
is a pointer read as an integer or was computed from a converted pointer;
InstCombine makes the same replacement. Forwarding every value instead changed
the IR of programs that compare no address, and another proof than
k-induction then decided the `kinduction_unread_local` tests.

The other passes that run after the marks are removed (tail call elimination,
loop-simplify, lcssa, mem2reg, function-attrs, inlining) do not rewrite
integer comparisons as pointer ones. The termination prover's InstCombine run
sees only functions without pointers.

A program's own pointer comparison has no conversion to mark and is still
decided by object (`mem_reuse_pointer_compare.c`).

## Results

Each false test has the same error in every form, run at 32 and 64 bits for
no-overflow, unreach-call and valid-memsafety. UBSan reports the overflow
natively in every form of the false tests, and in none of the safe twins.

| Test | Runs | Wrong SUCCESSFUL before | After |
|---|---|---|---|
| `mem_reuse_settle_false.c` | 42 | 8 | 0 |
| `mem_reuse_stored_false.c` | 24 | 24 | 0 |

On 20 no-overflow tasks (10 uthash, 10 ldv, 60 s) no verdict was lost. One
ldv task (pppox) ends as UNKNOWN after about 61 s in both builds and has the
same IR in both; it fell on either side of the limit. Preparing the IR of the
i915 driver takes 10.0 s before and 10.1 s after.

## What remains

If a store that may overwrite the address stands between the store and the
load, and InstCombine itself removes it (`*q = *q`), the load is replaced
only during that run and the comparison is still rewritten. This was so
before.

IR compiled with `-O2` may already hold the pointer comparison. Nothing in it
tells such a comparison from the program's own, so it is decided by object.

Follow-up issues: none
