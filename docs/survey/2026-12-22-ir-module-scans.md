# Reuse module evidence during IR preparation

Mutex and condition-variable calls recover the same source typedef and
fallback LLVM layout throughout the threaded annotation pass. Cache each
kind separately, including ambiguous lookups. The argument's own pointee
still takes precedence and is checked against the source size at each site.

For termination certificates, retain potential writers by function and
build dominators only on a dominance query. An indirect call split and
a direct-call rewrite both invalidate the caller before editing it. The
writer lists contain instructions, so the analysis reads current operands
and still runs the object-specific alias checks for every query.

Keep the final loop-simplify and LCSSA pass even when no overflow
instruction needs settling. Destructor inlining, thread transfer lowering
and model linking can all occur after the first pass. The intervening
mem2reg and loop pipeline is conditional on global promotion.

## Measurements

Release builds against d6bb3f0c3 on CPUs 20–29 with LLVM 23.1.6.
Compile C with clang -O0 -Xclang -disable-O0-optnone -g -emit-llvm -c
and compare the IR preparation time from --dump-ir-only. Median of
three alternating runs. Both emitted modules matched byte for byte
after removing the loader's three status lines.

* A pthread_create followed by 1,500 unrolled lock/unlock pairs on
  one global mutex took 0.209 to 0.025 s. All 3,000 calls retained size
  metadata.
* With --property termination, 250 calls through a two-function constant
  table indexed by a nondeterministic integer masked by one, plus a
  separate function with 12,000 unrolled multiply-adds, took 1.072 to
  0.864 s. Both modules had 500 target certificate annotations.

All 92 focused mutex, condition-variable, function-pointer, indirect
call and termination tests passed.

Follow-up issues: none
