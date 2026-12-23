# Preserve path prefixes when factoring a shared suffix

For (a and p) or (b and p), retain the original paths unless a and b are
complements. In that case the whole expression reduces to p. Existing
common-prefix and cross-operand rules remain enabled.

On esbmc-unix2/27_exStbFb.c, disabling just the shared right conjunct
rule recovered main's performance. Disabling only the cross-operand,
odd multiplier or concatenation comparison rules left the slowdown in
place. Three interleaved runs under local load on 09aa64c87, GCC Release
and LLVM 23.1.6 gave these median wall times and peak resident sizes.

| Build | Seconds | MiB |
|---|---:|---:|
| Main | 1.88 | 123 |
| Before correction | 5.48 | 260 |
| Complement-only suffix rule | 1.86 | 124 |

All runs gave the expected failed verification. Direct tests compare
each conjunct ordering against the solver and check that opposite paths
still recover the shared suffix.

Follow-up issues: none.
