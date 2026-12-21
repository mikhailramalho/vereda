# Three serial benchmarks from cbb9ed60d to 56529b48c

Two slowdowns reproduce over this 46-commit interval. The framebuffer case
spends more time in the final solver. The floppy case spends more time in a
solver call **inside the walk**. The array case is level in back-to-back runs.

## Four pairs in the original case order

Each row gives the median seconds for cbb9ed60d → 56529b48c. The brackets
give the minimum and maximum total. See the [24 individual measurements](2026-12-21-three-cases/paired.csv).

| Case | Walk | Final solve | Total | Peak MB |
| --- | ---: | ---: | --- | ---: |
| 27_exStbFb | 0.733 → 0.951 | 1.422 → 3.862 | 2.191 [2.043–3.837] → 4.854 [3.129–5.401] | 203 → 336 |
| array_4 | 0.449 → 0.553 | 4.571 → 6.673 | 5.097 [4.907–6.998] → 7.366 [4.819–8.678] | 74 → 74.5 |
| 32_floppy | 27.555 → 80.889 | 93.238 → 84.973 | 120.947 [112.182–151.762] → 166.598 [142.363–202.423] | 1857.5 → 1406 |

The two C cases got slower in all four pairs. Verdicts and failing source lines
stayed the same. The framebuffer case reached bounds 1, 2 and 4 and failed
array bounds at line 4218 (the property ordinal changed from 11 to 2).
Floppy failed at bound 1 on a null pointer in DriverEntry at line 2155.
The array proof succeeded at 1025 after 513 odd bounds.

Totals are Vereda's reported times. Walk and solve sum the rounded lines for
each bound, then take the median independently. This omits other phases and
can accumulate rounding error on the array test. The host was shared,
including some compilation on separate CPUs. Each timed verifier ran serially
on CPU 35. A long floppy run separates some measurements of the shorter
cases, leaving room for changes in host load. The [short controls](2026-12-21-three-cases/controls.csv)
instead run each pair consecutively, alternating which revision goes first.
Their instruction counts cover the entire command including the front end.

## array_4

Six consecutive pairs gave median totals of 4.6825 → 4.682 s, with five of
six slightly faster after. Walk took 0.369 → 0.335 s and solve 4.239 → 4.268 s.
Median retired user instructions fell from 19.276 to 19.161 billion.
Adding `--dump-smt-only --max-k-step 1025 --k-step 2 --dump-dir DIR`
to each array command produced 513 byte-identical pairs of SMT files.
The wide timing spread in the first table does not establish a slowdown.

The front end looks for the verifier relative to its own file. Calling an
absolute path to another checkout's vereda.py from build/ can therefore run
the other checkout's verifier. Each command here used its own front end and
explicit `--bin` and `--clang` paths. The runner checked the commit banner. Separate
execve traces of array IR preparation also confirmed the binary paths.

## 27_exStbFb

The immediate parent 08f97ef7a and commit 436e1b19d isolate #2229.
All six pairs got slower by 44–54%. Medians changed as follows.

| Walk (s) | Final solve (s) | Total (s) | Peak MB | User instructions (billions) |
| ---: | ---: | ---: | ---: | ---: |
| 0.717 → 0.771 | 1.608 → 2.748 | 2.355 → 3.555 | 196 → 354 | 9.27 → 12.36 |

The new encoding permits observed objects to move relative to each other
and to the hidden objects. At the original endpoints, full SMT dumps at
bounds 1, 2 and 4 have 115/115/117 → 591/591/593 assertions. The extra
476 per bound match the [layout counts](2026-12-21-free-order-cost.md)
of 17 observed and 20 hidden ranges at the last bound,
17 × 20 + 17 × 16 / 2 = 476. Dumping releases deferred free order.
These counts describe the full formulas. They do not measure how many
constraints were active during each live query. The final endpoint also
includes deferred publication (#2304) and aligned separation (#2313).
The adjacent pair establishes a large cost at #2229 without assigning
the entire endpoint difference to one commit.

## 32_floppy

I timed the walker's calls to checkSatAssuming, including preparation of
their operands, in a separate pair of complete runs. A single query inside
Walk::rangeBound accounted for over 99% of the reported walk each time.

| Revision | Query (s) | Walk (s) | Final solve (s) | Total (s) |
| --- | ---: | ---: | ---: | ---: |
| cbb9ed60d | 37.539 | 37.851 | 126.196 | 164.225 |
| 56529b48c | 94.317 | 94.787 | 76.370 | 171.432 |

The memcpy at line 2984 in FloppyDeviceControl copies a symbolic
DeviceName.Length into valueName. Although ExAllocatePoolWithTag was
asked for 64 wide characters, the stub at line 7233 returns the address
of the single char `_SLAM_alloc_dummy`. The walker asks whether the path
guard can hold with length greater than **one byte**. This is an internal
optimization query. The eventual counterexample concerns a different
operation. The stage called “Solving time” excludes this query.

A second probe stops immediately after this query. Each row below is a
single serial prefix run. The time covers just the query, while the retired
user instruction count covers the command up to that point.

| Revision | Query (s) | User instructions (billions) |
| --- | ---: | ---: |
| cbb9ed60d | 28.974 | 126.371 |
| 436e1b19d (#2229) | 32.089 | 128.284 |
| 35f4c216b (#2284) | 27.249 | 128.465 |
| 7010738df (#2306) | 59.649 | 301.988 |
| 3ccdf8fd9 (#2313) | 69.420 | 301.968 |
| 56529b48c (#2285) | 69.318 | 301.989 |

The jump occurs at #2306. The parent and child of the final change to
folded-loop metering (#2285) differ by less than 0.01% in instructions.
The slower query predates that change. It also arises well after #2229.
The [observed-object survey](2026-12-19-observed-objects.md) found no
observed objects in this case.

I relinked diagnostic binaries with one change at a time and repeated the
prefix run. Each variant below names its argument to probe.py alongside
`--range`. Use the resulting `NAME-probe` binary for `--NAME`.

| Revision | Diagnostic | Query (s) | User instructions (billions) |
| --- | --- | ---: | ---: |
| 56529b48c | `--eager` pins all size rows at the first symbolic lookup | 69.158 | 302.065 |
| 7010738df | `--prevload` restores the parent's Memory::load | 25.621 | 128.452 |
| 7010738df | `--prevbounds` restores the parent's outOfBounds and readable | 62.124 | 301.994 |
| 7010738df | `--prevnull` restores only the parent's nullEq assignment | 78.995 | 418.953 |
| 7010738df | `--prevint` builds intProv by direct equality, bypassing mayBe | 65.001 | 301.984 |

Restoring Memory::load alone recovers the old instruction count. The two
individual edits explored inside it give different results. Bypassing
the mayBe filter for integer provenance alone changes little. Restoring
the unfactored null test alone makes the query more expensive still.
This localizes the shift to the pointer-load encoding, with no evidence
for a single-line remedy. In particular, the cost is in solving the
resulting query, even though the time appears under Walk. None of these
prefix measurements predicts the exact change in end-to-end time, since
the final solve also varies and was faster at the later endpoint.

## Reproduction

I used LLVM and Clang 23.1.6, camada 0.27 with Bitwuzla 0.11.1,
mimalloc 3.7.0 and sv-benchmarks eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26.
The scripts expect Linux, perf access and separate Ninja builds. Set
LLVM to the toolchain root, CAMADA to the directory containing its CMake
package, MIMALLOC to the source directory, SV to sv-benchmarks/c and
D to a fresh temporary directory. The actual runs used RelWithDebInfo
(-O2 -g -DNDEBUG). The programs ran with the default checks on each C
file, including the default-mode run added to the floppy test header by
#2310. Neither C command parses the RUN comments.

```sh
P=$PWD/docs/survey/2026-12-21-three-cases
build_revision() {
    git worktree add --detach "$D/$1" "$2"
    cmake -S "$D/$1" -B "$D/$1/build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DDOWNLOAD_DEPENDENCIES=ON -DLLVM_DIR="$LLVM/lib/cmake/llvm" \
        -Dcamada_DIR="$CAMADA" -DMIMALLOC_SOURCE_DIR="$MIMALLOC" \
        -DRUSTC_EXECUTABLE="$(command -v rustc)"
    ninja -C "$D/$1/build" -j10 vereda models
}
build_revision before cbb9ed60d5704d67a2a0aa65ff9c3cf49137df44
build_revision after 56529b48c492cba87735b92d5a2b8f88cbed60dc
taskset -c 35 python3 -B "$P/measure.py" "$D/before" "$D/after" \
    "$SV" "$LLVM/bin/clang" "$D/logs" > "$D/paired.csv"

build_revision mid 08f97ef7a
cp "$D/mid/build/vereda" "$D/mid/build/pre-2229"
git -C "$D/mid" switch --detach 436e1b19d
ninja -C "$D/mid/build" -j10 vereda models
taskset -c 35 python3 -B "$P/controls.py" "$D/before" "$D/after" "$D/mid" \
    "$SV" "$LLVM/bin/clang" "$D/logs" > "$D/controls.csv"
```

[measure.py](2026-12-21-three-cases/measure.py) samples CPU cycles at
99 Hz for both sides of the first pair only. [controls.py](2026-12-21-three-cases/controls.py)
uses perf stat. The adjacent framebuffer pair shares an unchanged front
end and models. For the framebuffer assertion counts add
`--dump-smt-only --max-k-step 4 --dump-dir DIR` to each endpoint
command and count lines starting with `(assert` per file.

[probe.py](2026-12-21-three-cases/probe.py) compiles a temporary walker
object and links it ahead of the archive, leaving the regular verifier
intact. Use `python3 "$P/probe.py" "$D/before"` and repeat for after.
From each build directory, run
`taskset -c 35 ../vereda.py --bin "$PWD/query-probe" --clang "$LLVM/bin/clang" ../tests/esbmc/32_floppy.c`.
The expected exit status of both full runs is 1. For the shorter controls,
build each listed revision, pass `--range` to probe.py and run

```sh
taskset -c 35 perf stat -e instructions:u -- ../vereda.py \
    --bin "$PWD/range-probe" --clang "$LLVM/bin/clang" ../tests/esbmc/32_floppy.c
```

These controls stop after the first solver-backed range query and never
return a verification verdict. No verifier behavior changes in this PR.
