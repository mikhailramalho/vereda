# Constant subscripts of global arrays (#1447)

On main at `cca6b3aed` both known-bug loads report SUCCESSFUL. Clang
23 folds the original subscript before emitting the GEP. Its byte offset
is four in both the bad case and the legal read of `g[1]`. Reading the GEP
flags or the debug location cannot distinguish the two.

For C pointer checks under the default and valid-memsafety properties,
request clang's array-bounds trap. Clang evaluates the guard while it
still has the declared array extent and the original subscript. A failed
constant guard followed by a constant address inside a global gets a
source-located array bound check. The address can be the bare global
when the byte offset wraps to zero. The check describes the source bound
because a failed guard need not imply arithmetic overflow, for instance
when the subscript crosses into a neighbouring field.

Leaving every sanitizer branch in the CFG would duplicate variable
bounds checks and change loop recognition. The loader removes the
dedicated guard splits, deletes dead comparisons and rejoins the
continuations before processing the program. A probe reading `g[2]` and
summing `g[i]` for eight iterations had identical prepared main
instructions with and without the sanitizer after stripping metadata.
The original GEP and ordinary memory checks still handle dynamic
indices and accesses outside the global object.

Both promoted loads and the new zero-offset stores fail on their
respective targets. The legal reads and disabled pointer-check cases
succeed on ILP32 and LP64. Valid-memsafety reports FALSE_DEREF for
the original LP64 example. The targeted CTest run covering index wraps,
array loops, summaries, pointers, globals and memory properties had
573 passes, 93 skips and no failures.

The check relies on a dedicated clang trap and a folded global operand
at the continuation. A static pointer initializer gets no executable
guard at all. Its separate reproducer still reports SUCCESSFUL.

## Cost measurement (2026-12-16)

Compared main `60dc6291a` and the PR using their matching Python frontends,
clang 23.1.6, `--property-file valid-memsafety.prp`, an 8 GiB
address-space cap and a 60-second verification timeout. No implementation
changes were made for this measurement.

The sample contains the four largest Linux-driver `.i` files, four largest
BusyBox `.i` files, four largest `.i` files in the lowercase `memsafety-*`
directories, and ten lexicographically first C files in `memsafety`.
Four additional BusyBox tasks initially selected by their `valid-memsafety`
filenames were retained: 26 distinct tasks overall. The tree has no
uppercase `MemSafety-*` directories.

Front seconds are medians of three alternating paired measurements of clang
wall time (including its version probe) plus INFO IR preparation time, excluding
Python startup and IR printing. Driver and BusyBox front timings use a second,
isolated repeat with one verifier at a time. Other timings use at most four
concurrent verifiers. Total time includes the complete invocation. Peak MiB is
the maximum observed sum of subprocess-tree RSS, sampled every 20 ms in a
separate total-time rerun. Sampling can miss short peaks. T means killed at
60 seconds without a verdict; S/F/U mean SUCCESSFUL/FAILED/UNKNOWN. Timed-out
totals are lower bounds and their memory is only the peak within that window.
All numbers are guides on a shared machine, not benchmark-box estimates.

| Benchmark C task | KiB | Front main / PR (s) | Total main / PR (s) | Peak main / PR (MiB) | Verdict main / PR |
|---|---:|---:|---:|---:|---|
| `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-32_7a-drivers--gpu--drm--i915--i915.ko-entry_point.cil.out.i` | 6669.1 | 17.588 / 15.988 | ≥60 / ≥60 | 397.7 / 406.9 | T / T |
| `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-08_1a-drivers--gpu--drm--i915--i915.ko-entry_point.cil.out.i` | 6180.8 | 13.681 / 13.360 | ≥60 / ≥60 | 388.3 / 400.3 | T / T |
| `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-08_1a-drivers--gpu--drm--amd--amdgpu--amdgpu.ko-entry_point.cil.out.i` | 3994.2 | 8.357 / 6.729 | ≥60 / ≥60 | 623.7 / 661.7 | T / T |
| `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-32_7a-drivers--net--ethernet--broadcom--bnx2x--bnx2x.ko-entry_point.cil.out.i` | 3080.2 | 6.133 / 5.108 | ≥60 / ≥60 | 1516.3 / 1506.6 | T / T |
| `busybox-1.22.0/ls-incomplete-2.i` | 192.0 | 0.254 / 0.223 | ≥60 / ≥60 | 352.6 / 350.1 | T / T |
| `busybox-1.22.0/ls-incomplete-3.i` | 191.5 | 0.254 / 0.286 | ≥60 / ≥60 | 352.1 / 352.3 | T / T |
| `busybox-1.22.0/ls-incomplete-1.i` | 191.5 | 0.233 / 0.275 | ≥60 / ≥60 | 350.4 / 352.2 | T / T |
| `busybox-1.22.0/stty-2.i` | 184.0 | 0.220 / 0.183 | 0.75 / 1.23 | 91.4 / 91.0 | U / U |
| `memsafety-broom/linux-hlist-middle-data.i` | 124.1 | 0.057 / 0.047 | ≥60 / ≥60 | 447.1 / 485.5 | T / T |
| `memsafety-broom/linux-hlist-lst-data.i` | 124.0 | 0.054 / 0.057 | ≥60 / ≥60 | 441.2 / 471.0 | T / T |
| `memsafety-broom/linux-hlist-fst-data.i` | 123.9 | 0.059 / 0.051 | ≥60 / ≥60 | 482.9 / 482.3 | T / T |
| `memsafety-broom/sll-nested-linux-list.i` | 121.0 | 0.050 / 0.058 | ≥60 / ≥60 | 1526.2 / 1513.7 | T / T |
| `busybox-1.22.0-todo/mv-incomplete_true-no-overflow_true-valid-memsafety.i` | 158.1 | 0.146 / 0.155 | 0.91 / 0.98 | 95.3 / 90.6 | F / F |
| `busybox-1.22.0-todo/cp-incomplete_true-no-overflow_true-valid-memsafety.i` | 154.4 | 0.188 / 0.158 | 1.17 / 1.12 | 93.3 / 91.1 | F / F |
| `busybox-1.22.0-todo/tail_true-no-overflow_true-valid-memsafety.i` | 144.1 | 0.157 / 0.227 | 1.05 / 1.13 | 87.6 / 91.2 | F / F |
| `busybox-1.22.0-todo/chmod_true-no-overflow_true-valid-memsafety.i` | 137.4 | 0.123 / 0.157 | 0.94 / 1.09 | 89.5 / 90.9 | F / F |
| `memsafety/20020406-1.c` | 2.5 | 0.195 / 0.171 | 0.84 / 0.93 | 79.3 / 80.7 | F / F |
| `memsafety/20051113-1.c` | 1.7 | 0.102 / 0.114 | 0.73 / 0.89 | 83.4 / 79.8 | F / F |
| `memsafety/960521-1-1.c` | 0.6 | 0.136 / 0.104 | 0.90 / 0.72 | 76.5 / 83.2 | F / F |
| `memsafety/960521-1-2.c` | 0.6 | 0.147 / 0.113 | 2.80 / 2.63 | 108.4 / 109.0 | S / S |
| `memsafety/960521-1-3.c` | 0.6 | 0.120 / 0.127 | 0.72 / 0.60 | 75.9 / 64.8 | F / F |
| `memsafety/cmp-freed-ptr.c` | 0.7 | 0.101 / 0.120 | 0.54 / 0.56 | 72.5 / 77.8 | F / F |
| `memsafety/global-atexit-1.c` | 0.6 | 0.098 / 0.055 | 0.52 / 0.52 | 79.2 / 69.2 | S / S |
| `memsafety/global-atexit-2.c` | 0.6 | 0.066 / 0.055 | 0.63 / 0.45 | 66.8 / 69.4 | F / F |
| `memsafety/global-atexit-3.c` | 0.7 | 0.048 / 0.063 | 0.49 / 0.47 | 70.3 / 66.5 | S / S |
| `memsafety/global-atexit-5.c` | 0.6 | 0.051 / 0.052 | 0.36 / 0.45 | 66.9 / 70.4 | F / F |

The sum of the twelve selected large-file front-end medians is 46.940 s on
main and 42.364 s on the PR (-9.7%). The four multi-megabyte
driver medians decrease by 2–19%. These decreases should not be interpreted as
a sanitizer speedup: shared-machine variation is substantial. Several subsecond
samples increase by tens of milliseconds while others decrease. There is no
consistent measured front-end slowdown on the largest inputs, so the existing
implementation is retained. A guessed source-text filter could silently lose
checks through macros, includes, typedefs or constant expressions.

The ten ordinary-task verdicts match. The extra BusyBox verdicts match;
`stty-2` is UNKNOWN on both because of an unmodelled buffered formatting
conversion. The driver, three other BusyBox and four MemSafety cases time out
on both versions. Their eventual verdicts and completed total-time ratios remain
unverified. These censored totals cannot establish a few-percent bound on
completed total-time overhead.

The wrapped global load (`index_wrap_constant_global_false`) and zero-offset
store (`index_wrap_constant_global_store_false`) change from SUCCESSFUL on main
to FAILED with `array-bounds-violated` under valid-memsafety. Both native clang
builds using `-fsanitize=address,undefined -fno-sanitize-recover=all` terminate
with UBSan array-index diagnostics: index 4611686018427387905 into `int[4]`,
and index 4611686018427387904 into `unsigned int[4]`, respectively. The native
load harness supplies a trapping `__VERIFIER_assert`. No benchmark verdict
change required another native counterexample. Native ILP32 ASan could not link
because the installed compiler lacks its 32-bit ASan runtime.

CTest validation of the unchanged implementation:

- odd: 100% tests passed, 0 tests failed out of 3566; Total Test time (real) = 201.97 sec; 123 skipped.
- even: 100% tests passed, 0 tests failed out of 3566; Total Test time (real) = 226.19 sec; 126 skipped.

Follow-up issues: #1953
