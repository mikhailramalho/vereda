# Remaining fortified narrow and wide copies

This is the copy portion of #858, based on GitHub main
`51ac772235f7726943a95b81a5788d7b55195367`. It adds `__stpcpy_chk`,
`__stpncpy_chk`, `__strncpy_chk`, `__strcat_chk` and `__strncat_chk`, plus
`__wmemcpy_chk`, `__wmemmove_chk`, `__wmempcpy_chk`, `__wmemset_chk`,
`__wcscpy_chk`, `__wcpcpy_chk`, `__wcsncpy_chk`, `__wcpncpy_chk`,
`__wcscat_chk` and `__wcsncat_chk`. The checked formatted-output rules
remain separate work in #884; this change does not complete #858. The
persistent performance differences below remain unresolved in #894.

LLVM can lower checked calls with a provably sufficient bound to ordinary
`stpcpy` and `stpncpy`. Both were bodyless; include their ordinary models
so a checked call does not lose its semantics during IR preparation. A
symbolic-source regression with a provably sufficient bound exercises this
route, and a zero-count read-only test exposed the missing stpncpy model.

## Ordering and bounds

Fixed-count checked functions compare their element count with the supplied
bound before accessing either buffer. Equality is allowed. Wide checked bounds
count `wchar_t` elements, not bytes. The new wide copy and padding loops keep
counts in elements, avoiding the `n * sizeof(wchar_t)` wrap in the ordinary
wide primitive models. Return pointers distinguish the first NUL from the
end of an unterminated fixed-length copy; short copies pad through `n`.

An initially considered preflight length check for every string function was
rejected. It would hide an actual destination overflow that happens before a
later supplied-bound abort. Checked concatenation and wide string copies now
check the supplied bound before each character access, preserving earlier
writes and their actual-object checks. A zero bound stops these functions
before a source read; a zero count in a fixed-count call reads and writes
nothing, including through a read-only destination.

Narrow `__strcpy_chk` and `__stpcpy_chk` are different: generic glibc computes
`strlen(src)`, checks the supplied bound and only then copies. Keep the
existing strcpy model unchanged and implement stpcpy with that ordering.
Bounding their source scan or forcing a prefix-write failure would give the
wrong behavior. This distinction was checked against both generic source and
native x86 glibc, rather than inferred from the function names.

References: glibc [strcpy_chk][strcpy], [stpcpy_chk][stpcpy],
[strncat_chk][strncat] and [wcscpy_chk][wcscpy].

[strcpy]: https://codebrowser.dev/glibc/glibc/debug/strcpy_chk.c.html
[stpcpy]: https://codebrowser.dev/glibc/glibc/debug/stpcpy_chk.c.html
[strncat]: https://codebrowser.dev/glibc/glibc/debug/strncat_chk.c.html
[wcscpy]: https://codebrowser.dev/glibc/glibc/debug/wcscpy_chk.c.html

## Validation

Builds use LLVM 23.1.6, camada 0.27, mimalloc 3.7.0 and RelWithDebInfo on
this machine, pinned to CPUs 20--29. No second machine or local model was
used. The checkout and exact-main baseline are isolated clones under `/tmp`.

For each new entry point, tests check successful contents and return value,
insufficient supplied bounds, and actual object overflow with an inflated
supplied bound, on both ILP32 and LP64. Additional tests cover overlapping
moves, truncated copies without NUL, padding, zero counts, zero supplied
bounds and read-only destinations. Six independent tests combine actual
prefix overflow with a later supplied-bound abort. Separate narrow strcpy
and stpcpy controls require their preflight abort to suppress all copying.
Five wide-count tests use `SIZE_MAX / sizeof(wchar_t) + 1` to expose byte-count
wrap instead of accepting a spurious zero-byte copy.

Native guard-page tests place the destination's sole readable element just
before a protected page. All six interleaved functions fault on their second
write before reaching their supplied-bound abort, while narrow strcpy/stpcpy
abort before touching that page, on both pointer widths. Native tests use glibc 2.42. The native i386 runs
require leaving the sandbox because its seccomp policy otherwise terminates
every i386 executable with SIGSYS before the program runs.

An earlier correctness run and an overlapping provisional timing run preceded
the prefix-order correction. Those timings were stopped and discarded.
Final correctness and performance results are recorded below.

## Final results

The final-source Vereda suite selected 1,780 configurations: zero failures,
one existing skip (`path_facts_late_branch`), 103.51 seconds wall time.
The focused selection also completed with zero failures: 148 Vereda
configurations and four related imported configurations, including one
existing imported skip. The every-seventh imported sample selected 934
configurations and completed with zero failures, including its existing
skips. No existing test expectations or modes changed.

There are 124 new configurations. Exact-main execution fails 122 of their
expectations; the two narrow strcpy preflight-abort controls already pass on
main and are existing-behavior guards. Prepared IR retains all fifteen new
checked names at both pointer widths (30 checks). A final test-only review added direct ordinary `stpcpy` return/content
assertions to the symbolic-source regression; both configurations pass.
Prepared IR retains the ordinary call and its model body at both widths,
separately from the checked call and the stpncpy lowering dependency. The
final native harness agrees in all 72 return/content/padding/zero-count/abort cases, including both
empty and nonempty source cases for the lowering regression. All sixteen
guard-page cases agree with their expected abort or prefix-write fault.

The eighteen guardrail inputs have byte-identical prepared IR between base
and head after removing the temporary ModuleID and log prefix. Timing below
uses the final frozen source, after all of the correctness jobs completed.

## Performance guardrails

The first seventeen inputs are byte-for-byte matches of SV-Benchmarks
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25` (2026-11-05), verified against
the archived git objects. They are not taken from the newer local checkout
`5092e58a0044330c449b05177bb13027081af369`. Each uses its YAML data model
and unreach-call property; the eighteenth is `uthash_SFH_test9-2.i` with
`--unlimited-k-steps`. Each pair runs sequentially on one of CPUs 20--22,
with three pairs at a time, alternating the first build. The wall limit is
200 seconds and address-space limit 6 GB. No own correctness or build jobs
were running during this final sweep or its repeats. Other agents used
separate CPU sets on the same host, so these are diagnostic local timings.

All eighteen verdicts agree, with no errors, timeouts or censored CPU/RSS
samples. Total CPU, including compilation, is 1,901.45 seconds on main and
1,844.89 seconds on the candidate (-2.97%). Individual variation is much
larger than that total; it does not establish a speedup. Initial CPU and RSS
changes are recorded below. The largest initial RSS increase is 9.45%.

| Task | Base CPU s | Head CPU s | CPU | RSS |
| --- | ---: | ---: | ---: | ---: |
| combinations/Problem05_label40+token_ring.02.cil-1 | 123.47 | 143.41 | +16.1% | +3.7% |
| combinations/Problem05_label41+token_ring.01.cil-1 | 147.65 | 133.17 | -9.8% | +1.7% |
| combinations/Problem05_label44+token_ring.02.cil-1 | 106.23 | 119.07 | +12.1% | +0.5% |
| combinations/Problem05_label47+token_ring.01.cil-1 | 111.71 | 120.48 | +7.9% | +2.8% |
| combinations/gcd_1+newton_2_5 | 121.13 | 162.90 | +34.5% | +9.4% |
| combinations/gcd_1+newton_3_5 | 140.07 | 118.83 | -15.2% | -0.9% |
| combinations/gcd_2+newton_3_7 | 114.38 | 112.45 | -1.7% | +0.4% |
| floats-nonlinear/coral-benchmark20 | 120.89 | 117.89 | -2.5% | +8.6% |
| hardness/hardness_kloop_100_1loop_file-46 | 2.55 | 2.45 | -3.9% | +0.0% |
| hardness/hardness_kloop_50_1loop_file-76 | 1.78 | 1.73 | -2.8% | +0.1% |
| hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl | 161.32 | 124.24 | -23.0% | -2.4% |
| neural-networks/log_5_unsafe.c-amalgamation | 141.77 | 116.15 | -18.1% | -5.1% |
| neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation | 140.97 | 131.70 | -6.6% | +2.1% |
| neural-networks/softmax_7_unsafe.c-amalgamation | 129.00 | 117.95 | -8.6% | +0.4% |
| seq-pthread/cs_fib_longer-1 | 111.66 | 85.69 | -23.3% | +2.3% |
| hardness/hardness_kloop_100_1loop_file-172 | 7.65 | 7.63 | -0.3% | -0.5% |
| nla-digbench-scaling/fermat1-ll_valuebound20 | 85.96 | 114.59 | +33.3% | +3.0% |
| uthash-2.0.2/uthash_SFH_test9-2 | 133.26 | 114.56 | -14.0% | +6.4% |

The base and candidate executable `.text` sections also match byte-for-byte
(SHA256 `738cfbf42cb12413193bfeb8327239e2bee5f0c4ff643a0280e88de50c43e4d8`).
The model additions produce no prepared-IR differences on these inputs.

All five apparent CPU slowdowns were repeated in reversed build order,
again with three workers and no own competing jobs. All ten executions
completed with matching verdicts and no censored samples:

| Repeated task | Base CPU s | Head CPU s | CPU | RSS |
| --- | ---: | ---: | ---: | ---: |
| combinations/Problem05_label40+token_ring.02.cil-1 | 101.86 | 111.55 | +9.5% | +0.6% |
| combinations/Problem05_label44+token_ring.02.cil-1 | 95.98 | 120.93 | +26.0% | -0.0% |
| combinations/Problem05_label47+token_ring.01.cil-1 | 105.12 | 125.93 | +19.8% | -2.2% |
| combinations/gcd_1+newton_2_5 | 107.79 | 112.95 | +4.8% | -4.0% |
| nla-digbench-scaling/fermat1-ll_valuebound20 | 81.00 | 88.55 | +9.3% | +1.2% |

Four CPU slowdowns remain above 5% in both orders: label40, label44,
label47 and fermat1. They are unresolved; the aggregate reduction does not
clear them. The gcd slowdown falls from 34.48% to 4.79% on the repeat.
Repeated RSS changes range from -4.02% to +1.16%.

A further ELF comparison finds every SHF_ALLOC section identical between
executables, including its address, size and content. Nevertheless, the
models bitcode differs, and identical prepared IR does not prove identical
allocation history or solver execution. The repeat's differences are mostly
in solving: for label44, accumulated solve time is 69.335 seconds on main
and 91.696 seconds on the candidate, while preparation is 0.268 and 0.275
seconds. This evidence is not sufficient to attribute the persistent timing
differences to noise, or to claim a regression-free performance result.


## Bounded solver-query diagnostic

Run label44 and fermat1 under the same normal incremental property flags,
adding `--dump-smt-too --dump-dir`, with the same 200-second wall and 6 GB
limits. Each base/head pair runs sequentially; the two tasks run on separate
CPUs. All four runs complete with the expected matching verdicts. CPU is
137.64 versus 152.64 seconds for label44 and 109.08 versus 130.36 seconds
for fermat1. These diagnostic timings include dumping and are not folded
into the eighteen-case totals.

Every actual dumped query is byte-identical between base and head, including
its declaration/definition order and assumptions. Operator counters also
match. The table gives the shared SHA256 and the number of counted SMT
operator applications (excluding top-level declaration, definition, assert
and check commands) for each bound. Full counters are kept in the local
validation artifact.

| Task id | Formula | Shared SHA256 | Operator applications |
| --- | --- | --- | ---: |
| 3 | formula-k1.smt2 | bf804c69222a46431895aa6c37e7b657a84a754c04ea7705a50f378b6b4187a6 | 53 |
| 3 | formula-k3.smt2 | b6a1cc48aef6df58936f2ab619eb6102f61ba2eb5f60c8b2207abd0e6f90bab7 | 33516 |
| 3 | formula-k5.smt2 | 115dc64068ce0e21e2de3629c874c000de4290b856b0a47495df86d4e7ac200a | 161749 |
| 3 | formula-k7.smt2 | ca572d3a1d9a61fa0d341167e95f24d3de43f822f46c8629b26ce7a254cb305a | 295851 |
| 3 | formula-k9.smt2 | 6006c594a6ea76eed2ea254908f5d27d5114e4caa22bcaec961ea7cef7ebbd95 | 431053 |
| 17 | formula-k1.smt2 | c1fe0ff57d061ffba97870704ffceab9e5b13708202cd6c3d37258e70291b28e | 40 |
| 17 | formula-k3.smt2 | 27b6023ae2f8bd5ab875f33fe281590bdd11ad15e27d9efd7acfeeb7859cd904 | 412 |
| 17 | formula-k5.smt2 | 103a7d1188117b4486dabe8ccc7ff8f9a812da7877eda237d9f483b04cfec205 | 1106 |
| 17 | formula-k7.smt2 | 77674a4a52c02e0d4a8bdf9cf37017d4fa4d4a4bc7d39daf1865ac1f9e312eda | 2152 |
| 17 | formula-k9.smt2 | dc736e4b01a3427272df890d16918143d1885b18b47ac464420872e0391e2760 | 3550 |

Thus this diagnostic shows no formula or serialized ordering change at any
reached bound of these two outliers. It does not establish identical internal
solver state, heap layout or machine conditions. The persistent positive
measurements remain unresolved; no additional feature changes or speculative
optimizations were made to hide them.

Follow-up issues: #884 (fortified formatted output), #887 (ordinary wide
primitive byte-count wrapping), #894 (persistent timing differences with
identical solver queries).
