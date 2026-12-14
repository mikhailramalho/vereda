# Reuse of freed addresses where an address leaves SSA (#1667)

Recorded 2026-12-12.

Vereda answered VERIFICATION SUCCESSFUL, at `-m32` and `-m64`, on a program
that saves a heap block's address in a global, frees the block, allocates
again and compares the new address with the saved one. glibc hands the freed
block back, so the program reaches `reach_error`. Heap reuse (#753) is on
only where the module flag `vereda.address-compares` is set, and
`keepAddressCompares` set it only where two `ptrtoint` reached one `icmp`
through SSA arithmetic. Here one side went through memory, so the flag stayed
off and the second block could never take the first's address. The same shape
gave a wrong TRUE under valid-memcleanup: the program returns early without
freeing the block that took the saved address.

## When a program observes an address

A program can tell a reused address from a fresh one only through pointers
converted to integers. The analysis follows each `ptrtoint`'s value forward
through integer arithmetic, selects, phis, casts other than `inttoptr`,
`freeze`, and the intrinsics InstCombine can fold a comparison through
(`bswap`, `bitreverse`, `fshl`, `fshr`, `abs`, and the min and max ones), and
looks at the users it leaves that set through:

- a comparison (`icmp`, a conditional branch, `switch`) observes the address
  when its operands, traced back, come from two conversions (the old rule)
  or pass through a phi, which may carry the same conversion's value from an
  earlier iteration;
- any other user observes it: a store, a call, a return, an `inttoptr`, an
  address computation. From there the value can meet a later conversion in
  another iteration or function, which SSA cannot show;
- a `__vereda_check_*` call or a UBSan report (`__ubsan_handle_*`) does not:
  it reads the value to decide or print a property, which the program never
  sees. Without this, `(uintptr_t)p % 4` turned reuse on through the divisor
  report's dividend argument.

A conversion compared only with constants, such as an alignment test, still
leaves the flag off (`mem_reuse_align.c`).

Before InstCombine, the conversions behind two kinds of use go through
`__vereda_keep_address`:

- an observing comparison, as before: InstCombine turns it into a comparison
  of the pointers, through differences and byte swaps too, which the walker
  makes by object (`mem_reuse_bswap.c`: `bswap(q) == bswap(p)` became
  `q == p` while the trace stopped at the call);
- an `inttoptr` whose pointer, through selects, phis and address
  computations, is compared with a non-constant pointer or leaves the
  function (returned, stored, passed to a call other than a check).
  InstCombine folds `inttoptr(ptrtoint p)` back to `p`, so `(int *)a == q`,
  with `a` taken before `p` was freed, became an object comparison of `p`
  with `q`, which never holds (`mem_reuse_rebuilt.c`). Only where a call
  that may free (not an intrinsic, a check or a `nofree` function) can run
  between the conversion and the `inttoptr`, by CFG reachability: without
  one, the fold is right and keeps `p`'s provenance. Keeping it there broke
  `github_9937_nested.c` at `-m64`, where SROA reads a union's pointer to
  `arr + 100` back through `ptrtoint` and `inttoptr`; looked up by address,
  a pointer that far past `arr` no longer points into it, so `u.p == arr + 100`
  failed (`mem_reuse_union_past_end.c`, which fails at `-m32` too without
  the condition).

Other uses only set the flag. A first version kept every conversion an
observing use traced back to. That made `mem_roundtrip_table_safe.c`, which
rebuilds pointers from a table through integers and dereferences them, look
every entry up by address: 3.5 s and 7.7 s on main, 72 s and over 100 s with
it, at `-m32` and `-m64`, and the vereda label's second half ran out of time.
A rebuilt pointer that is only dereferenced or compared with null keeps the
fold; with the rule above the test takes main's times (3.2 s and 7.3 s).

## Tests

All at `-m32` and `-m64`, `--unwind 3`. Native runs: clang 23 with glibc, and
`-fsanitize=address,undefined` (clang 21's runtime for `-m32`, as the
LLVM 23 release has no i386 one). Exit 42 is `reach_error`.

| test | main | change | glibc | ASan+UBSan |
|---|---|---|---|---|
| `mem_reuse_global.c` (the issue's program) | SUCCESSFUL | FAILED | 42 | 0 |
| `mem_reuse_global_live.c` (saved address still live) | SUCCESSFUL | SUCCESSFUL | 0 | 0 |
| `mem_reuse_global_cleanup.c` (valid-memcleanup) | SUCCESSFUL | FAILED | 1, q leaked | 0 |
| `mem_reuse_loop.c` (one conversion through a phi) | SUCCESSFUL | FAILED | 42 | 0 |
| `mem_reuse_loop_live.c` (earlier block still live) | SUCCESSFUL | SUCCESSFUL | 0 | 0 |
| `mem_reuse_roundtrip.c` (saved address back through `inttoptr`) | SUCCESSFUL | FAILED | 42 | 0 |
| `mem_reuse_rebuilt.c` (`(int *)a == q`) | SUCCESSFUL | FAILED | 42 | 0 |
| `mem_reuse_rebuilt_live.c` (first block still live) | SUCCESSFUL | SUCCESSFUL | 0 | 0 |
| `mem_reuse_bswap.c` (byte-swapped addresses) | SUCCESSFUL | FAILED | 42 | 0 |
| `mem_reuse_bswap_live.c` (first block still live) | SUCCESSFUL | SUCCESSFUL | 0 | 0 |
| `mem_reuse_union_past_end.c` (unreach-call, no `--unwind`) | SUCCESSFUL | SUCCESSFUL | 0 | 0 |
| `mem_reuse_align.c` (`--dump-ir-only`, flag stays off) | off | off | 0 | 0 |

ASan's quarantine never hands a freed block straight back, so under ASan the
FAILED tests take the safe branch and the sanitizers report nothing; glibc
shows the violation is real.

## Census

The flag over every MemSafety and ReachSafety-Heap task/property pair (6,529,
`-m32`/`-m64` as the task says, IR loading only with `--dump-ir-only`): main
(5d1c93fda) sets it on 290, the change on 806. It turns on for 516 and off
for none: 228 Juliet, 192 uthash, 41 MemSafety-Arrays, 39 MemSafety-Concurrency,
9 busybox, the rest single digits. A sample of 80 of the 516 (the value
returned in 44, stored in 33, passed to a call in 4, used in an address in 1,
some in two) shows why: almost all are C pointer differences (clang's
`sub.ptr.sub`) that are returned (a `strlen` written as `s - str`) or stored
(uthash's `hho`, the offset of its handle in the element), plus `uintptr_t`
values passed to calls (libvsync's locks).

A C pointer difference is defined only within one object, where reuse
changes nothing, but the IR cannot tell it from `(uintptr_t)q - a` with `a`
saved before a free, which is defined and can show reuse. The rule stays
conservative. Wrapping rebuilt pointers and following intrinsics, added
after a review, leave the 806 unchanged.

## Comparison

60 tasks drawn with `random.Random(1667)` from the 516, main's binary and the
change side by side, 60 s each: 41 answered alike by both, all right; 15 timed
out with both and 4 gave UNKNOWN with both. No verdict changed, no wrong
answer, no lost answer. The 41 common answers took 15.16 s with main and
14.31 s with the change; none took more than 20% longer. The first version
gave the same verdicts on the same 60 tasks; the comparison was not rerun
after the review's fixes.

## Not done

Pointer differences now turn reuse on for 516 tasks that did not need it.
The comparison shows no cost on 60 of them at 60 s, but the 19 that gave no
answer with either binary were not measured past that. A review's probes
found gaps that predate this change: addresses read through a union or
`memcmp` with no `ptrtoint`, blocks an allocator coalesces or splits, and
stack slots reused across calls; comparing a dangling pointer with a new one
(no conversion, the old value indeterminate under C17 6.2.4p2) also stays
SUCCESSFUL.

Follow-up issues: #1676 (the 516 newly flagged tasks at the full limit; telling a
C pointer difference from integer subtraction of addresses), #1677 (union and
memcmp reads without `ptrtoint`, coalesced and split blocks, stack reuse).
