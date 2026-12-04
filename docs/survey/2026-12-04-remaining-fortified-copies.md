# Remaining fortified narrow and wide copies

This is the copy portion of #858, based on GitHub main
`51ac772235f7726943a95b81a5788d7b55195367`. It adds `__stpcpy_chk`,
`__stpncpy_chk`, `__strncpy_chk`, `__strcat_chk` and `__strncat_chk`, plus
`__wmemcpy_chk`, `__wmemmove_chk`, `__wmempcpy_chk`, `__wmemset_chk`,
`__wcscpy_chk`, `__wcpcpy_chk`, `__wcsncpy_chk`, `__wcpncpy_chk`, `__wcscat_chk`
and `__wcsncat_chk`. The checked formatted-output rules remain separate work in
#884; this change does not complete #858. Initial timing outliers prompted a
later fixed-path control, which did not reproduce the label44 slowdown. The
path, process-layout or host cause remains unresolved in #894.

LLVM can lower checked calls with a provably sufficient bound to ordinary
`stpcpy` and `stpncpy`. Both were bodyless; include their ordinary models so a
checked call does not lose its semantics during IR preparation. A
symbolic-source regression with a provably sufficient bound exercises this
route, and a zero-count read-only test exposed the missing stpncpy model.

## Ordering and bounds

Fixed-count checked functions compare their element count with the supplied
bound before accessing either buffer. Equality is allowed. Wide checked bounds
count `wchar_t` elements, not bytes. As in glibc, the fixed-count functions then
call the ordinary copy (wmemcpy, wmemmove, wcsncpy and a new wcpncpy model, of
which wcsncpy is now a wrapper). glibc's own byte count wraps there too: natively,
`__wmemcpy_chk(d, s, SIZE_MAX / 4 + 1, SIZE_MAX / 4 + 1)`, and the same count
for wmemmove, wmempcpy, wcsncpy and wcpncpy, returns normally.
The ordinary models' wrap is #887. A first version copied element by element to
avoid the wrap, which left a loop to unroll: a 2,000-element `__wmemcpy_chk` gave
UNKNOWN at bound 384 where plain wmemcpy answers in 0.2 seconds. Return pointers distinguish the first NUL from the end of an
unterminated fixed-length copy; short copies pad through `n`.

An initially considered preflight length check for every string function was
rejected. It would hide an actual destination overflow that happens before a
later supplied-bound abort. Checked concatenation and wide string copies now
check the supplied bound before each character access, preserving earlier writes
and their actual-object checks. A zero bound stops these functions before a
source read; a zero count in a fixed-count call reads and writes nothing,
including through a read-only destination. That includes `__strncat_chk` and
`__wcsncat_chk`: glibc writes their final NUL only when the last character
copied was not NUL, so a zero count leaves the destination alone (native glibc
runs `__strncat_chk(c, "abc", 0, 2)` on a const `c` cleanly). `__strcat_chk` and
`__wcscat_chk` are the bounded forms with a `SIZE_MAX` count, whose final NUL
write is then unreachable, and `__wcscpy_chk` is `__wcpcpy_chk` returning the
destination.

Narrow `__strcpy_chk` and `__stpcpy_chk` are different: generic glibc computes
`strlen(src)`, checks the supplied bound and only then copies. Keep the existing
strcpy model unchanged and implement stpcpy with that ordering. Bounding their
source scan or forcing a prefix-write failure would give the wrong behavior.
This distinction was checked against both generic source and native x86 glibc,
rather than inferred from the function names.

References: glibc [strcpy_chk][strcpy], [stpcpy_chk][stpcpy],
[strncat_chk][strncat] and [wcscpy_chk][wcscpy].

[strcpy]: https://codebrowser.dev/glibc/glibc/debug/strcpy_chk.c.html
[stpcpy]: https://codebrowser.dev/glibc/glibc/debug/stpcpy_chk.c.html
[strncat]: https://codebrowser.dev/glibc/glibc/debug/strncat_chk.c.html
[wcscpy]: https://codebrowser.dev/glibc/glibc/debug/wcscpy_chk.c.html

## Validation

Builds use LLVM 23.1.6, camada 0.27, mimalloc 3.7.0 and RelWithDebInfo on this
machine, pinned to CPUs 20--29. No second machine or local model was used. The
checkout and exact-main baseline are isolated clones.

For each new entry point, tests check successful contents and return value,
insufficient supplied bounds, and actual object overflow with an inflated
supplied bound, on both ILP32 and LP64. Additional tests cover overlapping
moves, truncated copies without NUL, padding, zero counts, zero supplied bounds
and read-only destinations. Six independent tests combine actual prefix overflow
with a later supplied-bound abort. Separate narrow strcpy and stpcpy controls
require their preflight abort to suppress all copying. A 2,000-element test
checks that the fixed-count wide functions answer as their ordinary models do,
without a bound.

Native guard-page tests place the destination's sole readable element just
before a protected page. All six interleaved functions fault on their second
write before reaching their supplied-bound abort, while narrow strcpy/stpcpy
abort before touching that page, on both pointer widths. Native tests use glibc
2.42. The native i386 runs require leaving the sandbox because its seccomp
policy otherwise terminates every i386 executable with SIGSYS before the program
runs.

An earlier correctness run and an overlapping provisional timing run preceded
the prefix-order correction. Those timings were stopped and discarded. Final
correctness and performance results are recorded below.

## Final results

The final-source Vereda suite selected 1,780 configurations: zero failures, one
existing skip (`path_facts_late_branch`), 103.51 seconds wall time. The focused
selection also completed with zero failures: 148 Vereda configurations and four
related imported configurations, including one existing imported skip. The
every-seventh imported sample selected 934 configurations and completed with
zero failures, including its existing skips. No existing test expectations or
modes changed.

There are 124 new configurations. Exact-main execution fails 122 of their
expectations; the two narrow strcpy preflight-abort controls already pass on
main and are existing-behavior guards. Prepared IR retains all fifteen new
checked names at both pointer widths (30 checks). A final test-only review added
direct ordinary `stpcpy` return/content assertions to the symbolic-source
regression; both configurations pass. Prepared IR retains the ordinary call and
its model body at both widths, separately from the checked call and the stpncpy
lowering dependency. The final native harness agrees in all 72
return/content/padding/zero-count/abort cases, including both empty and nonempty
source cases for the lowering regression. All sixteen guard-page cases agree
with their expected abort or prefix-write fault.

The eighteen guardrail inputs have byte-identical prepared IR between base and
head after removing the temporary ModuleID and log prefix. Timing below uses the
final frozen source, after all of the correctness jobs completed.

## Performance guardrails

The first seventeen inputs are byte-for-byte matches of SV-Benchmarks
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25` (2026-11-05), verified against the
archived git objects. They are not taken from the newer local checkout
`5092e58a0044330c449b05177bb13027081af369`. Each uses its YAML data model and
unreach-call property; the eighteenth is `uthash_SFH_test9-2.i` with
`--unlimited-k-steps`. Each pair runs sequentially on one of CPUs 20--22, with
three pairs at a time, alternating the first build. The wall limit is 200
seconds and address-space limit 6 GB. No own correctness or build jobs were
running during this final sweep or its repeats. Other agents used separate CPU
sets on the same host, so these are diagnostic local timings.

All eighteen verdicts agree, with no errors, timeouts or censored CPU/RSS
samples. Total CPU, including compilation, is 1,901.45 seconds on main and
1,844.89 seconds on the candidate (-2.97%). Individual variation is much larger
than that total; it does not establish a speedup. Initial CPU and RSS changes
are recorded below. The largest initial RSS increase is 9.45%. Task IDs and
shortened names are used consistently in the original and reverse-order tables.

| ID | Task | Base CPU s | Head CPU s | CPU | RSS |
| ---: | --- | ---: | ---: | ---: | ---: |
| 1 | label40/token_ring.02 | 123.47 | 143.41 | +16.1% | +3.7% |
| 2 | label41/token_ring.01 | 147.65 | 133.17 | -9.8% | +1.7% |
| 3 | label44/token_ring.02 | 106.23 | 119.07 | +12.1% | +0.5% |
| 4 | label47/token_ring.01 | 111.71 | 120.48 | +7.9% | +2.8% |
| 5 | gcd_1+newton_2_5 | 121.13 | 162.90 | +34.5% | +9.4% |
| 6 | gcd_1+newton_3_5 | 140.07 | 118.83 | -15.2% | -0.9% |
| 7 | gcd_2+newton_3_7 | 114.38 | 112.45 | -1.7% | +0.4% |
| 8 | coral-benchmark20 | 120.89 | 117.89 | -2.5% | +8.6% |
| 9 | hardness100/46 | 2.55 | 2.45 | -3.9% | +0.0% |
| 10 | hardness50/76 | 1.78 | 1.73 | -2.8% | +0.1% |
| 11 | lazyMod.brp2.4 | 161.32 | 124.24 | -23.0% | -2.4% |
| 12 | log_5_unsafe | 141.77 | 116.15 | -18.1% | -5.1% |
| 13 | poly_8_8_8 | 140.97 | 131.70 | -6.6% | +2.1% |
| 14 | softmax_7 | 129.00 | 117.95 | -8.6% | +0.4% |
| 15 | cs_fib_longer-1 | 111.66 | 85.69 | -23.3% | +2.3% |
| 16 | hardness100/172 | 7.65 | 7.63 | -0.3% | -0.5% |
| 17 | fermat1/valuebound20 | 85.96 | 114.59 | +33.3% | +3.0% |
| 18 | uthash_SFH_test9-2 | 133.26 | 114.56 | -14.0% | +6.4% |

The base and candidate executable `.text` sections also match byte-for-byte
(SHA256 `738cfbf42cb12413193bfeb8327239e2bee5f0c4ff643a0280e88de50c43e4d8`). The
model additions produce no prepared-IR differences on these inputs.

All five apparent CPU slowdowns were repeated in reversed build order, again
with three workers and no own competing jobs. All ten executions completed with
matching verdicts and no censored samples:

| ID | Repeated task | Base CPU s | Head CPU s | CPU | RSS |
| ---: | --- | ---: | ---: | ---: | ---: |
| 1 | label40/token_ring.02 | 101.86 | 111.55 | +9.5% | +0.6% |
| 3 | label44/token_ring.02 | 95.98 | 120.93 | +26.0% | -0.0% |
| 4 | label47/token_ring.01 | 105.12 | 125.93 | +19.8% | -2.2% |
| 5 | gcd_1+newton_2_5 | 107.79 | 112.95 | +4.8% | -4.0% |
| 17 | fermat1/valuebound20 | 81.00 | 88.55 | +9.3% | +1.2% |

Four apparent CPU slowdowns exceeded 5% in both initial orders: label40,
label44, label47 and fermat1. Those earlier observations motivated the controls
below; the aggregate reduction alone did not clear them. The gcd slowdown falls
from 34.48% to 4.79% on the repeat. Repeated RSS changes range from -4.02% to
+1.16%.

A further ELF comparison finds every SHF_ALLOC section identical between
executables, including its address, size and content. Nevertheless, the models
bitcode differs, and identical prepared IR does not prove identical allocation
history or solver execution. The repeat's differences are mostly in solving: for
label44, accumulated solve time is 69.335 seconds on main and 91.696 seconds on
the candidate, while preparation is 0.268 and 0.275 seconds. At this stage the
evidence was insufficient to attribute the timing differences to noise or to
claim a regression-free performance result. The subsequent fixed-path control
below tests that attribution further.

## Bounded solver-query diagnostic

Run label44 and fermat1 under the same normal incremental property flags, adding
`--dump-smt-too --dump-dir`, with the same 200-second wall and 6 GB limits. Each
base/head pair runs sequentially; the two tasks run on separate CPUs. All four
runs complete with the expected matching verdicts. CPU is 137.64 versus 152.64
seconds for label44 and 109.08 versus 130.36 seconds for fermat1. These
diagnostic timings include dumping and are not folded into the eighteen-case
totals.

Every actual dumped query is byte-identical between base and head, including its
declaration/definition order and assumptions. Operator counters also match. The
table gives the shared SHA256 and the number of counted SMT operator
applications (excluding top-level declaration, definition, assert and check
commands) for each bound. The full-query hashes cover each complete serialized
query.

| Task | Bound | Operator applications |
| --- | ---: | ---: |
| label44 | 1 | 53 |
| label44 | 3 | 33516 |
| label44 | 5 | 161749 |
| label44 | 7 | 295851 |
| label44 | 9 | 431053 |
| fermat1 | 1 | 40 |
| fermat1 | 3 | 412 |
| fermat1 | 5 | 1106 |
| fermat1 | 7 | 2152 |
| fermat1 | 9 | 3550 |

Shared SHA256 values:

```text
label44, bound 1
bf804c69222a46431895aa6c37e7b657a84a754c04ea7705a50f378b6b4187a6
label44, bound 3
b6a1cc48aef6df58936f2ab619eb6102f61ba2eb5f60c8b2207abd0e6f90bab7
label44, bound 5
115dc64068ce0e21e2de3629c874c000de4290b856b0a47495df86d4e7ac200a
label44, bound 7
ca572d3a1d9a61fa0d341167e95f24d3de43f822f46c8629b26ce7a254cb305a
label44, bound 9
6006c594a6ea76eed2ea254908f5d27d5114e4caa22bcaec961ea7cef7ebbd95
fermat1, bound 1
c1fe0ff57d061ffba97870704ffceab9e5b13708202cd6c3d37258e70291b28e
fermat1, bound 3
27b6023ae2f8bd5ab875f33fe281590bdd11ad15e27d9efd7acfeeb7859cd904
fermat1, bound 5
103a7d1188117b4486dabe8ccc7ff8f9a812da7877eda237d9f483b04cfec205
fermat1, bound 7
77674a4a52c02e0d4a8bdf9cf37017d4fa4d4a4bc7d39daf1865ac1f9e312eda
fermat1, bound 9
dc736e4b01a3427272df890d16918143d1885b18b47ac464420872e0391e2760
```

Thus this diagnostic shows no formula or serialized ordering change at any
reached bound of these two outliers. It does not establish identical internal
solver state, heap layout or machine conditions. The earlier positive
measurements were unexplained at this diagnostic stage. No feature changes or
speculative optimizations were made to hide them. In the subsequent fixed-path
control below, label44 means are 151.865 seconds for main models and 143.820 for
candidate models. The base/head pair changes by -11.45%; the head/base pair by
+0.77%. The previous label44 slowdown does not reproduce with fixed paths. This
supports path, process-layout or host sensitivity, without isolating the cause
or proving a speedup. #894 remains open.

## Fixed-path performance control

This follow-up to #894 uses committed model source
`c90bb9831e0b8e3db3de171538475ab0b8350fe1` and exact main
`51ac772235f7726943a95b81a5788d7b55195367`. No model or executable code changed
for this experiment.

### Control

The earlier reverse-order measurements retained positive CPU differences for
four guardrails despite identical loaded ELF sections and prepared IR. A normal
incremental diagnostic also found all actual SMT dumps identical at bounds 1, 3,
5, 7 and 9 for label44 and fermat1. This experiment tests label44 alone with
executable and model paths fixed.

The current driver has no `--models-dir` option: it reads `models-32.bc` and
`models-64.bc` from the executable's parent directory. Copy one executable to
one fixed slot and replace only those two model files between completed runs.
Compile the exact archived label44 fixture once through the front end's own
compilation routine. Use its captured verifier command directly, fixing the
input bitcode path too; ordinary front-end invocations create random temporary
bitcode names, which otherwise change verifier argv.

Every measured run uses the same executable path, binary bytes, input bitcode,
argv, working directory and CPU 20. The command retains normal incremental BMC,
entry main, unreach-call, unlimited steps and k-step 2. Run base/head followed
by head/base, strictly serially, with a 200-second wall limit and
6,000,000,000-byte address-space limit. No own build, test or other benchmark
job overlaps. Other agents may use disjoint cores on this host. Compilation is
performed once before timing, so these control CPU times do not include
compilation and are not added to the original eighteen-case aggregate.

Before each run, verify the binary, input and selected model hashes; after each
run, verify the binary and selected model hashes again. After waiting for the
measured command, refuse to swap models if any process still has this exact
executable path as argv[0]. All four runs complete; no surviving executable is
found between swaps. The command below shows the captured flags; executable and
input paths are held constant, with `fixture.bc` denoting the one fixed bitcode
file:

```sh
vereda --no-banner --incremental-bmc --entry main \
  --property unreach-call --unlimited-k-steps --k-step 2 fixture.bc
```

The binary, input and model hashes below identify the exact bytes checked for
each run.

Fixed executable SHA256:
`f06af8d31f62e109c8cf5a1ecdbd90c0d88ee667c599d06ae8af2433ba758315`. Fixed input
bitcode SHA256:
`3ed9f5f7f6ca6abad01542260b69b736c4bfa679b960c14d5f2ae51efd9810dd`. The ILP32
model hashes actually selected are:

| Model source | models-32.bc SHA256 |
| --- | --- |
| main | a06e98da6db95771a96b3a513fbf2fc7d7a508c57b4538d30bf31704aba31ddb |
| candidate | ea0b8ea4687cb7c922b95b85d7d693544cd808a5e73b457c1be1d661bfb62e6f |

### Completed results

| Run | Models in fixed slot | Wall s | CPU s | RSS KiB | Verdict |
| ---: | --- | ---: | ---: | ---: | --- |
| 1 | base | 151.372 | 150.79 | 787,124 | FAILED |
| 2 | head | 134.041 | 133.52 | 765,976 | FAILED |
| 3 | head | 154.675 | 154.12 | 786,496 | FAILED |
| 4 | base | 153.574 | 152.94 | 779,332 | FAILED |

All four return exit 1 with the expected FAILED reachability verdict. There are
no timeouts, errors or censored CPU/RSS samples.

The first pair changes CPU by -11.45% with candidate models; the reverse pair
changes it by +0.77%. The two-run means are 151.865 seconds for main models and
143.820 seconds for candidate models (-5.30%). The previous label44 slowdown
(+12.09%, then +25.99% in reversed build order) does not reproduce with these
fixed paths and serial execution. Even the two executions with identical
candidate models differ by 20.60 CPU seconds.

This control supports path/process-layout or host sensitivity rather than a
stable slowdown caused solely by candidate model contents. It does not isolate
binary path from input/cwd/layout or machine variation, because the control
fixes those together, and it covers only label44. It is not evidence of a
speedup or a universal absence of performance regressions. No allocator fix or
additional feature change was attempted.

### Reproducing the fixed-path control

Build main and the candidate with the same toolchain. Copy one executable into
one fixed slot and keep it unchanged. Compile the archived C fixture once, using
the front end's flags, to a fixed bitcode path. For this C input and
unreach-call property there are no additional sanitizer flags. Set
`control_clang` to LLVM 23 clang, `control_src` to the archived C fixture, and
`control_bc` to the fixed output bitcode path. The source is
`c/combinations/Problem05_label44+token_ring.02.cil-1.c` in the archive:

```sh
python3 - "$control_clang" "$control_src" "$control_bc" <<'PY'
import subprocess
import sys
import vereda

subprocess.run(
    [sys.argv[1], *vereda.CLANG_FLAGS, "-m32", "-ffp-contract=off",
     sys.argv[2], "-o", sys.argv[3]], check=True)
PY
```

Run that compilation from the repository so `import vereda` finds the front end.
For each selected model set, copy its two bitcode libraries into the fixed
executable slot, check their hashes, and then run this command from one
unchanged working directory. Set `selected_build` to the selected main or
candidate build and `control_slot` to the fixed executable directory:

```sh
cp "$selected_build"/models-{32,64}.bc "$control_slot"/
taskset -c 20 /usr/bin/time -f '%U %S %M' \
  timeout -k 2 200 prlimit --as=6000000000 -- \
  "$control_slot/vereda" --no-banner --incremental-bmc --entry main \
  --property unreach-call --unlimited-k-steps --k-step 2 "$control_bc"
```

Use main, candidate, candidate, main order. Wait for each execution and verify
no instance of the fixed executable survives before copying the next model set.
Keep the same executable, input path, command arguments, working directory,
environment and core throughout. These controls do not require a `--models-dir`
option or any driver change.

Follow-up issues: #884 (fortified formatted output), #887 (ordinary wide
primitive byte-count wrapping), #894 (unresolved performance attribution).
