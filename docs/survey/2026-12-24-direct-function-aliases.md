# Resolve direct aliases of functions before analysis

In nightly run 51510907550 the Linux MTD task
32_7_cpp_single_drivers-mtd-chips-cfi_cmdset_0001.cil.out stopped at
bound 1 on the unsupported value @cfi_cmdset_0003. The kernel exports
cfi_cmdset_0003 and cfi_cmdset_0200 as aliases of cfi_cmdset_0001.
Even without a call, an initializer referring to either symbol can
bring the alias into the symbolic memory state.

Resolve uses in the shared IR reader before any call graph or address
analysis. Replacing the alias by the original function also rewrites
nested constant expressions such as a pointer converted to an integer
in an export table. A forwarding function would have a distinct
address. Require a definition, identical function type and address
space, and non-interposable linkage at both ends. Leave data aliases,
indirect functions, casts and other unsupported forms alone.

## Checks

Build Release with LLVM 23.1.6 and Bitwuzla 0.11.1. Compare main
de6100ef6 with this change. Run vereda-wrapper.py --arch 64
-p properties/unreach-call.prp INPUT --incremental-bmc --k-induction
using both cfi_cmdset_0001 YAML inputs in ldv-linux-3.4-simple.
Each run has a separate witness directory and a 160 s measurement
limit. On main, cpp_single returned UNKNOWN on the alias and the
cilled variant found its expected error.

Both revised runs returned FALSE_REACH at k=1. The cpp_single driver
reached ldv_blast_assert at line 18300 in 37.25 s using 598 MB. The
cilled version reached line 13988 in 31.74 s using 507 MB. These are
single runs under concurrent load. All 206 focused CTests covering
aliases, indirect calls, function pointers and addresses, global
initializers, ptrtoint and call targets passed without skips.

The new C tests cover static export records, integer addresses,
pointer identity, distinct functions, direct calls and calls through
a volatile pointer on both ILP32 and LP64. Separate IR controls check
that a weak alias and a weak target still yield UNKNOWN.

Follow-up issues: none.
