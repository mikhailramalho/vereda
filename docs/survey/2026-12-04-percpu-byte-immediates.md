# Promoted constants in per-CPU byte stores

Issue: #910. Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`.

The two speakup inputs have four per-CPU `movb` stores to the byte-sized
`reporting_keystroke` bool. Their CIL operands are i32 constants 1 and 0, with
constraints `=*m,qi,*m`. The existing kernel-atomic lowering required the value
type to match the memory type, leaving all four calls refused.

The lowering now remembers that the instruction was GS-relative before
normalizing away the segment prefix. Only a per-CPU mov with explicit 8-bit
width, an i8 memory operand, the exact constraint shape above and an i32
constant fitting a signed or unsigned byte may truncate its input to i8. The
original opcode must literally be `movb` followed by a space or tab; a register
modifier cannot establish the size of an immediate-only instruction. All checks
run before emitting IR. The instruction then uses the existing one-CPU atomic
exchange lowering. Other memory widths, dynamic wide operands and other
operation shapes retain their existing guards.

A general integer-truncation rule was rejected: a dynamic i32 printed as `%eax`
is not a valid source for `movb`. Native compilation of that control fails. A
dynamic register form using `%b1` and register-only `q` is valid and stores the
low byte natively, but remains outside this constant-only change; that support
is tracked in #926. No shared modifier parser change is made here. An unsized
`mov %b1` with an immediate is also invalid: clang reports an ambiguous
instruction. The final explicit-opcode gate keeps that control UNKNOWN.

## Correctness

The positive fixture covers unsigned 0x80, signed -2, adjacent bytes, and both
bool constants with the original address spellings. It runs in both 64-bit and
32-bit verifier modes. A negative fixture asserts the wrong byte value; two
others retain UNKNOWN for the invalid unmodified wide-register and
unsized-immediate forms. The focused eight-test set also covers the existing
per-CPU and memory-width guards; all eight passed. The three new feature
configurations stop at unsupported memory-writing asm on the exact base.

Native LLVM 23.1.6 at -O0, -fno-pie and -no-pie compiles and runs the exact
positive asm forms. A constructor checks that the native GS base is zero; it
does not rewrite the assembly. The wrong-byte assertion aborts. The unmodified
dynamic register control fails compilation, while the explicit byte-register
control compiles and runs. These native executions are 64-bit only; the separate
32-bit check is a verifier regression.

Prepared IR from each unchanged original input has two refused byte stores on
base and none on head, replaced by two i8 atomic exchanges. Its one remaining
per-CPU byte read is unchanged. IR output was capped at 64 MiB; there are no
progressive SMT dumps in this validation.

The final Vereda suite selected 1,969 tests: 1,968 passed, one existing test was
skipped (`vereda/path_facts_late_branch`), and none failed, in 123.04 seconds.
The final imported asm/atomic sample selected 43 tests: 12 passed, 31 were
skipped, and none failed, in 2.35 seconds.

All builds and tests ran locally on CPUs 30-39, with at most eight build or
suite workers. The base IR stage was rebuilt from the exact main revision, its
executable and identical models saved, then the candidate restored and the full
head rebuilt before final suites. Source and binaries remained frozen during
each validation or timing stage. Temporary files use this checkout's build
directory because the shared tmpfs was nearly full. No older issue's
measurements are reused.

## Original inputs and performance setup

The actual workflow pin is SV-Benchmarks
`55691fcec091b80732d047a59aca1a37ac2453c8`. Both original source files and their
YAML metadata were checked against pinned Git objects and upstream HEAD
`033f2a20c9384f79225e98d060a7b3719d5a66e7`: all are unchanged. The reachability
property is unchanged too. Both YAML files specify LP64 and expect true. Neither
source is rewritten.

The measured candidate preceded the final explicit-opcode guard. Its two
original inputs ran base then candidate with a 60-second cap and 4 GiB
address-space limit. The separate historical 18-case screen uses its frozen
revision `f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`, alternating execution
order, a 200-second cap and 6 GB address-space limit. Both stages start after
correctness suites and use at most three workers on CPUs 30-32. Other agents run
on disjoint cores of this host; shared caches and memory remain uncontrolled, so
timings are diagnostic.

The original inputs are censored on both binaries. The 4.2-rc1 speakup input
reaches the 60-second cap on both. The consumption speakup input ends with
allocation failure under the 4 GiB address-space cap after 51.14 seconds on base
and 51.94 seconds on the candidate. Neither reproduces the old asm refusal
within these limits, and no full-task unblocking or additional completed SV-COMP
verdict is demonstrated. The structural four-site removal and native-backed
regressions establish the new support.

The measured candidate screen has 18 matching completed verdicts and no censored
runs. None crosses the benchmark regression thresholds: candidate above 1.5
times base and at least 2 seconds or 200 MiB higher. Its maximum wall ratio is
1.048; its maximum external peak-RSS ratio is 1.062. These are candidate
measurements, not final-binary timings.

After correcting the opcode guard, the preserved measured-candidate source was
rebuilt for comparison. Prepared IR is byte-identical between that source and
the final version for all 18 guardrails and both original inputs. Only the
temporary ModuleID header line is removed; all instructions and debug metadata
remain in the comparison. Each dump is capped at 64 MiB. No final-binary
retiming was performed and no speedup is claimed.

Measured-candidate source SHA-256:
`df423bfda36b5897bde865e411e5be9a21efb2a1b502321d8023b3850ae1058b`

Final source SHA-256:
`d6d627321ec61a996899e209abbb98e0b7a47ac1d0d66c57243217a95d14f2bc`

| Case | Base s | Cand s | Base MiB | Cand MiB | Verdict |
| ---: | ---: | ---: | ---: | ---: | --- |
| 1 | 106.40 | 101.30 | 761.3 | 774.9 | FAILED |
| 2 | 94.19 | 97.80 | 778.6 | 788.2 | FAILED |
| 3 | 99.60 | 95.29 | 776.9 | 771.1 | FAILED |
| 4 | 101.30 | 102.80 | 791.8 | 789.0 | FAILED |
| 5 | 109.90 | 108.80 | 271.8 | 288.6 | SUCCESSFUL |
| 6 | 105.70 | 106.40 | 308.4 | 323.2 | SUCCESSFUL |
| 7 | 103.60 | 102.70 | 235.2 | 235.8 | FAILED |
| 8 | 105.50 | 105.90 | 891.2 | 871.4 | FAILED |
| 9 | 1.51 | 1.41 | 137.7 | 137.7 | SUCCESSFUL |
| 10 | 1.01 | 1.01 | 129.3 | 128.7 | SUCCESSFUL |
| 11 | 114.81 | 114.21 | 274.4 | 266.4 | FAILED |
| 12 | 12.12 | 12.22 | 225.5 | 226.9 | FAILED |
| 13 | 101.60 | 102.10 | 683.0 | 689.6 | FAILED |
| 14 | 9.82 | 9.92 | 171.6 | 161.5 | FAILED |
| 15 | 82.98 | 83.18 | 309.4 | 311.0 | SUCCESSFUL |
| 16 | 7.21 | 7.21 | 132.9 | 134.9 | SUCCESSFUL |
| 17 | 78.38 | 78.68 | 734.6 | 725.8 | SUCCESSFUL |
| 18 | 81.08 | 84.98 | 518.0 | 512.3 | SUCCESSFUL |

Historical case identifiers:

1. `combinations/Problem05_label40+token_ring.02.cil-1`
2. `combinations/Problem05_label41+token_ring.01.cil-1`
3. `combinations/Problem05_label44+token_ring.02.cil-1`
4. `combinations/Problem05_label47+token_ring.01.cil-1`
5. `combinations/gcd_1+newton_2_5`
6. `combinations/gcd_1+newton_3_5`
7. `combinations/gcd_2+newton_3_7`
8. `floats-nonlinear/coral-benchmark20`
9. `hardness/hardness_kloop_100_1loop_file-46`
10. `hardness/hardness_kloop_50_1loop_file-76`
11. `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl`
12. `neural-networks/log_5_unsafe.c-amalgamation`
13. `neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation`
14. `neural-networks/softmax_7_unsafe.c-amalgamation`
15. `seq-pthread/cs_fib_longer-1`
16. `hardness/hardness_kloop_100_1loop_file-172`
17. `nla-digbench-scaling/fermat1-ll_valuebound20`
18. `uthash-2.0.2/uthash_SFH_test9-2`

Follow-up issues: #926 (valid promoted byte-register operands).
