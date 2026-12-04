# Bounded byte input models

Date: 2026-12-04. Issue: #820. Base: ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4.
Final tested source: d562382e117f14b60e35177c5db64956860e2974.

Bodyless read, recv and recvfrom calls returned an unconstrained signed integer
and overwrote the buffer object. A caller that placed a terminator at the
returned offset could miss its buffer, leaving atoi without a terminator and
increasing the incremental bound until timeout.

The models return -1 or a nonnegative count bounded by the unsigned request.
Converting the nonnegative result to size_t avoids erasing successful reads when
a request above SSIZE_MAX would become negative if cast to ssize_t. The result
type itself provides the signed maximum. The large-count interval
overapproximates Linux input; POSIX leaves oversized read requests
implementation-defined.

Payload writes cover an independent prefix up to n, at least as long as a
returned nonnegative count. Zero and error results may follow earlier copies
inside the same call. Linux UDP can copy a bad-checksum datagram, revert its
iterator without restoring bytes, then retry with a shorter message or return
zero/error. read can receive from sockets too, so an unknown descriptor cannot
promise untouched bytes past r or an untouched payload at zero. Payload bytes
beyond n stay unchanged, and n == 0 touches no payload.

recvfrom copies a nondeterministic source address bounded by the caller capacity
and untruncated address length, then reports that full length. The length store
precedes the address copy, matching Linux and preserving aliasing order. Errors
admit an unchanged address or partial address effects independent of already
copied payload. A null source address ignores its length pointer. No socket-
family length bound is invented.

The input primitive reuses store checks for null, freed, expired and readonly
pointers, and an overflow-free whole-range length check. It reports at the user
call site without artificial endpoint stores. Filtered input properties omit
readonly preconditions rather than assuming away a write. Pointer-check
disabling and property filtering add no safe-range assumption. The full constant
extent uses the existing term-length range API when it exceeds the byte-count
path limit; it is never clipped to object capacity. Unsupported range
representations still produce UNKNOWN.

Small requests use an eight-bit nondeterministic copied count when n <=
UCHAR_MAX; larger requests retain the full unsigned-long range. This branch is
an exact representation choice, not an assumption that limits requests. Dumped
SMT for the thirteen-byte Juliet receive confirms an eight-bit copied-count leaf
zero-extended by 56 bits into the existing 64-bit predicates, replacing a 64-bit
leaf. Requests and signed results retain their native width.

Supported receive flags are MSG_PEEK, MSG_DONTWAIT, MSG_WAITALL and MSG_OOB in
any combination, including zero. Other flags explicitly produce UNKNOWN. Linux
MSG_TRUNC can return a datagram length greater than n, or discard TCP data
without writing it. Descriptor/socket state and stronger regular-file EOF
effects remain tracked in #841.

Contracts checked against Linux read(2), recv(2), tcp(7), and Linux v6.18
udp_recvmsg, __sys_recvfrom, move_addr_to_user and checksum-on-copy code:

- https://man7.org/linux/man-pages/man2/read.2.html
- https://man7.org/linux/man-pages/man2/recv.2.html
- https://man7.org/linux/man-pages/man7/tcp.7.html
- https://github.com/torvalds/linux/blob/v6.18/net/ipv4/udp.c
- https://github.com/torvalds/linux/blob/v6.18/net/socket.c
- https://github.com/torvalds/linux/blob/v6.18/net/core/datagram.c

## Validation

All targets use RelWithDebInfo, LLVM 23.1.6 and camada 0.27. Builds and tests
are pinned to CPUs 20-24,60-64 with at most ten workers. Paired timings use one
worker per physical core 20-24, the same core for both revisions, and alternate
baseline/head order. No own build or suite runs during timings. Other workers
use disjoint physical cores; shared cache and host load still vary.

The final 33 source fixtures run 43 executions, including 32/64-bit large
counts, genuine offset wraps with checks enabled/disabled/filtered, source-
address aliasing, zero requests, short/zero/error effects, and
null/freed/expired/readonly failures. Nineteen fixture expectations fail on
exact main. An initial deterministic fixture draft lost helper definitions
during source slicing before models were linked. Final helper definitions carry
__attribute__((used)); dumped IR confirms their definitions and intended call
paths before claiming forced-case coverage.

Final source d562382e passes 1559 own-suite executions in 121.89 seconds: 1558
pass and the existing path_facts_late_branch KNOWNBUG skips. The imported
stride-seven sample selects 934 tests and finishes in 45.34 seconds: 444 pass
and 490 retain expected skips, within the 300-second overall cap. All seventeen
imported source files matching an input declaration/call also retain their
verdicts: nine pass and eight skip in 109.83 seconds. Existing imported recv
calls use zero flags, so unsupported flags remove no existing supported verdict.

The exact Juliet fixtures come from svcomp27-freeze at
512ee1818822b96cec1b27341112a9d3b46c8d5a, confirmed by Actions run 46948623690.
Both sources and YAMLs are unchanged at current SV-Benchmarks main
631007d5eeb26a086fecf40a0bb3f4e46289d731. The good/bad
CWE190_Integer_Overflow__int_connect_socket_add_04 pair retains YAML LP64, the
original no-overflow property and incremental BMC. Public benchmark bodies are
unchanged.

Final affected timings below are medians of three repetitions, except the
original main timeout. The good no-overflow case takes 1.41 seconds in the final
repetitions versus the original 200.20-second timeout. The bad twin remains
FALSE_OVERFLOW with recvResult == 13 in its fourteen-byte buffer and data ==
INT_MAX. Its small stable time cost is 0.71 to 0.81 seconds; RSS rises from
76760 to 83576 KiB, or 8.88 percent. The targeted improvement therefore has
a small, stable time and memory cost on the bad twin.

| Task/checks | Main | Final | Main/final RSS KiB |
| --- | --- | --- | --- |
| good, no-overflow | timeout 200.20 s | TRUE 1.41 s | timeout / 64316 |
| bad, no-overflow | FALSE 0.71 s | FALSE 0.81 s | 76760 / 83576 |
| good, default | false bounds 0.21 s | SUCCESSFUL 4.31 s | 50348 / 78864 |
| bad, default | false bounds 0.21 s | SUCCESSFUL 0.91 s | 50412 / 50412 |

Default C verification does not instrument signed overflow. The bad task's
default SUCCESSFUL result describes the selected checks, not its no-overflow
property, which remains correctly FALSE. Removing false bounds failures changes
the default verdicts, so those timings are not equal-proof speed comparisons.

## Prefix representation measurements

Five alternating three-way repetitions compared exact main, the frozen original
model and each refinement on the bad no-overflow case. The original
model/checker source is 0e9c7724f0f8d57ef9639979c26ef278f2d8efd5. Absolute
medians below are from each variant's own paired batch; host variation also
changes its main median.

| Variant | Main/final seconds | Main/final RSS KiB | RSS change |
| --- | --- | --- | --- |
| original nondet endpoint stores | 0.81 / 1.01 | 77252 / 87804 | +13.7% |
| zero endpoint stores | 0.81 / 1.01 | 77252 / 89212 | +15.5% |
| direct check-only call | 0.71 / 1.51 | 76784 / 96052 | +25.1% |
| guarded check-only call | 0.81 / 1.01 | 76696 / 87712 | +14.4% |
| guarded, byte-sized small count | 0.81 / 0.91 | 76820 / 83576 | +8.8% |

Constant endpoint values did not help. Dropping the positive-length wrapper lost
useful nonzero facts before range construction and was worse. Retaining that
wrapper while removing artificial writes preserved checks, but the small-count
width reduction was needed to meet the memory allowance. The final affected
repetitions above validate the accepted variant separately.

## Eighteen guardrails

The seventeen archived tasks use SV-Benchmarks
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25, their YAML data models and unreach-
call property. The eighteenth is the requested literal uthash_SFH_test9-2.i
fixture with --unlimited-k-steps, default host width and default checks, without
YAML's ILP32 override. Its SHA256 is
778ae56da35cd6f76543ff08bc620656616568b3c6e9da25e5ff1225725ede1c. Every timed
run has a 200-second wall limit and a 6 GB address-space limit.

These guardrails were timed on the original source committed as 0e9c7724, with
nine initial timing outliers repeated twice in reverse/forward order: 72 timed
executions in total. None calls an input model. For final source d562382e, all
eighteen prepared modules are identical to the frozen version after LLVM's strip
pass removes debug/local names and the temporary ModuleID line is removed. None
contains the input primitive. The eighteen timing runs were therefore reused for
the final input refinement rather than retimed. Final own/imported/affected
validation was rerun on d562382e.

Guardrail task stems:

1. combinations/Problem05_label40+token_ring.02.cil-1
2. combinations/Problem05_label41+token_ring.01.cil-1
3. combinations/Problem05_label44+token_ring.02.cil-1
4. combinations/Problem05_label47+token_ring.01.cil-1
5. combinations/gcd_1+newton_2_5
6. combinations/gcd_1+newton_3_5
7. combinations/gcd_2+newton_3_7
8. floats-nonlinear/coral-benchmark20
9. hardness/hardness_kloop_100_1loop_file-46
10. hardness/hardness_kloop_50_1loop_file-76
11. hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl
12. neural-networks/log_5_unsafe.c-amalgamation
13. neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation
14. neural-networks/softmax_7_unsafe.c-amalgamation
15. seq-pthread/cs_fib_longer-1
16. hardness/hardness_kloop_100_1loop_file-172
17. nla-digbench-scaling/fermat1-ll_valuebound20
18. uthash_SFH_test9-2.i (default host)

Times below are wall seconds. Repeated outliers report the median of three
pairs; other tasks retain their initial pair. RSS compares per-build median
peaks. Every verdict agrees with main in every run.

| ID | Initial base/head | Reported base/head | Time | RSS |
| --- | --- | --- | --- | --- |
| 1 | 119.92/115.01 | 119.92/115.01 | -4.1% | -3.8% |
| 2 | 104.50/109.91 | 103.31/102.71 | -0.6% | +2.0% |
| 3 | 111.31/106.50 | 111.31/106.50 | -4.3% | +0.4% |
| 4 | 115.61/120.12 | 115.61/120.12 | +3.9% | -0.5% |
| 5 | 123.12/119.62 | 123.12/119.62 | -2.8% | -1.1% |
| 6 | 114.31/119.52 | 114.31/119.52 | +4.6% | -4.1% |
| 7 | 119.22/112.21 | 115.52/112.21 | -2.9% | +0.3% |
| 8 | 112.71/118.02 | 112.71/118.02 | +4.7% | -0.1% |
| 9 | 1.81/1.71 | 1.51/1.51 | +0.0% | -0.0% |
| 10 | 1.31/1.31 | 1.31/1.31 | +0.0% | +0.1% |
| 11 | 129.63/122.53 | 126.53/123.82 | -2.1% | +0.3% |
| 12 | 115.42/123.63 | 116.11/119.43 | +2.9% | +0.4% |
| 13 | 113.31/124.22 | 117.52/119.42 | +1.6% | -1.0% |
| 14 | 131.33/114.32 | 121.83/114.32 | -6.2% | -0.2% |
| 15 | 87.39/91.39 | 87.39/91.39 | +4.6% | +1.3% |
| 16 | 8.22/8.12 | 8.22/8.12 | -1.2% | +1.4% |
| 17 | 149.55/141.84 | 143.85/141.84 | -1.4% | +0.4% |
| 18 | 110.31/103.00 | 103.31/103.00 | -0.3% | +4.3% |

Initial positive timing outliers disappear in reversed-order confirmation: the
largest positive median change among them is 2.9 percent, while other initial
pairs remain below five percent. Softmax retains a negative median difference
but reverses sign in one pair and has substantial baseline spread, so no broad
speedup is claimed. Default-host uthash is effectively unchanged, with a 4.3
percent median RSS rise.

A separate exact-main lifetime-analysis gap is tracked in #844: a volatile read
through a returned uninitialized local is not rejected, while its initialized
twin is. Both retain the volatile load, but only the initialized twin receives
lifetime markers. This predates the input model and is not repaired here;
detected expired-pointer checks are preserved by the new primitive.

Follow-up issues: #841, #844.
