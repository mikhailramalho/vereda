# Leak checks at function returns

Return-time leak checks rebuilt their known-byte pointer summary at every
arrival, including inactive stack storage. They also specialized every
register root before asking whether it could name a heap allocation.

## Exact shortcuts and reuse

Register roots whose candidate set contains no heap allocation bypass capture.
Candidates over-approximate the value, so capture cannot turn such a value
into a heap root. Heap-containing roots retain the original capture and exact
selector construction.

The known-byte scan enumerates source object IDs directly from the persistent
trie, without visiting each object's byte subtree. It excludes inactive stack
sources before scanning their bytes. Field partitions use their owner's
stack activity. Unusual source IDs retain their previous treatment. Shared
and separate provenance arrays retain their existing processing.

A persistent known-byte snapshot and per-object lists of distinct provenance
terms share byte summaries across returns. Trie differences invalidate only
objects whose byte membership or provenance changes; data-only changes do not
invalidate a provenance summary. This comparison also handles branch switches
and restored states, without assuming a linear execution history. Candidate
expansion and edge predicates are recomputed, preserving changes caused by
address exposure without a memory write. Declared root-slot decoding and the
complete graph are still rebuilt; the cache specifically eliminates repeated
byte traversal for untouched objects.

The graph schema, captured guards and check-emission sites are unchanged.
No shortcut depends on elapsed time or an approximate solver answer.

## Regression and native checks

Five C regressions cover growing live heap state across small callees, an
ignored returned allocation, an allocation retained only in a dead frame,
a block retained by a caller local, and a callee clearing the caller's last
pointer. All run under both data models. The safe cases remain SUCCESSFUL;
the other three remain FAILED. Matched before/after runs give identical leak
property IDs for all ten cases. The trie reference-map test checks object
enumeration after mutations and copies.

Compiled natively with Clang -g -O0 -fsanitize=address,undefined and run with
detect_leaks=1, all five agree with their expectations: LeakSanitizer reports a
leak for the three FAILED cases and nothing for the two SUCCESSFUL ones, and
no ASan or UBSan diagnostic appears.

The complete labeled CTest inventory was covered in bounded batches: 9,234
passed, 127 skipped, zero failed. All skips are pre-existing FUTURE (123) or
KNOWNBUG (4) cases; no CORE case skipped. The two prescribed shard commands
hit their 295-second limits, so subsequent batches selected only unfinished
tests. The guard-mutation target passed all 22 mutations, with zero
unnoticed or invalid mutations.

## Measurement method

The baseline is a separate build of main at d61958235, with the
patch removed and the same compiler and configuration. Each executable stays
beside its own model bitcode. An older 513e994c binary differs in check
counts and was used only for early diagnostics. These measurements do
not reproduce the older b65ec63 profile exactly.

The synthetic program keeps N separate heap blocks in a caller array, invokes
a small callee during allocation and once more per block, then frees every
block. Each callee creates fresh stack storage. The bound is N + 1. Walk-only
measurements dump SMT instead of spending the comparison in solving. The
regression size is N = 32 and is fully verified in both data models.

Median walk seconds from three runs, alternating binary order:

| N | Before | After |
| ---: | ---: | ---: |
| 8 | 0.008 | 0.008 |
| 32 | 0.121 | 0.120 |
| 64 | 0.747 | 0.721 |
| 128 | 5.826 | 4.949 |

Hacl_Bignum256_arithmetic_fixed uses the wrapper’s unlimited-bound schedule
1, 3, 7, 15, with valid-memsafety. SMT dumping skips solver time; the controller
stops after the k=15 walk. A finite max-k-step changes this workload and is
not used for this comparison. Walk seconds:

| Bound | Before | After |
| ---: | ---: | ---: |
| 7 | 16.105 | 11.122 |
| 15 | 38.618 | 26.818 |

These final measurements run without other owned builds, tests or verifier
processes. The machine is shared, so timings remain guides. Both HACL walks
emit the same check counts (202 at 7, 249 at 15) and object counts (565, 989).


The two IR perf-tracker cases use identical saved IR before and after, default
checks and SMT-dump mode. At unwind 2, 32_floppy.c.ll walked in 78.821 / 64.261
seconds; at unwind 7, 27_exStbFb.c.ll walked in 8.585 / 7.376 seconds (before /
after). Neither slowed in these runs. These local timings are guides; other
jobs share the machine.

## Wrapper sample

The 60-second sample runs all 40 rows of a HACL task list and five
sorted tasks for each memsafety/list directory group and each memory property
(20 additional task/property pairs). Verifier concurrency is three. Results:
42 timeouts, one UNKNOWN, four TRUE, seven FALSE_MEMCLEANUP, two FALSE_MEMTRACK,
two FALSE_FREE and two FALSE_DEREF. All 17 definitive answers agree with the
expected labels and subproperties. Unknown results establish no
verdict agreement. Individual task rows and logs remain in the build artifacts.

| Task | Property | Expected | Result |
| --- | --- | --- | --- |
| c/hacl-star/Hacl_Bignum256_32_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_32_arithmetic_dynamic_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_arithmetic_dynamic_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_arithmetic_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_arithmetic_fixed_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum32_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum32_arithmetic_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_32_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_32_arithmetic_dynamic_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_32_arithmetic_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_32_arithmetic_fixed_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_arithmetic_dynamic_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_arithmetic_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum4096_arithmetic_fixed_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum64_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum64_arithmetic_fixed_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Ed25519_verify_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Hash_SHA3_256_stream_dynamic.yml | valid-memsafety | true | UNKNOWN |
| c/hacl-star/Hacl_Hash_SHA3_256_stream_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Hash_SHA3_sha3_256_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_MAC_Poly1305_mac_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_P256_ecdsa_nohash_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_P256_ecdsa_sha256_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_P256_ecdsa_sha384_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_P256_ecdsa_sha512_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_P256_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Streaming_HMAC_SHA1_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_32_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_32_arithmetic_dynamic_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_32_arithmetic_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_32_arithmetic_fixed_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_arithmetic_dynamic_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_arithmetic_fixed.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum256_arithmetic_fixed_memtrack.yml | valid-memsafety | false (valid-memtrack) | TIMEOUT |
| c/hacl-star/Hacl_Bignum32_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Bignum64_arithmetic_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Hash_SHA3_sha3_256_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/hacl-star/Hacl_Hash_SHA3_shake256_dynamic.yml | valid-memsafety | true | TIMEOUT |
| c/memsafety/20020406-1.yml | valid-memsafety | false (valid-memtrack) | FALSE_MEMTRACK |
| c/memsafety/20051113-1.yml | valid-memsafety | false (valid-memtrack) | FALSE_MEMTRACK |
| c/memsafety/960521-1-1.yml | valid-memsafety | false (valid-free) | FALSE_FREE |
| c/memsafety/960521-1-2.yml | valid-memsafety | true | TRUE |
| c/memsafety/960521-1-3.yml | valid-memsafety | false (valid-deref) | FALSE_DEREF |
| c/memsafety/global-atexit-1.yml | valid-memcleanup | false | FALSE_MEMCLEANUP |
| c/memsafety/global-atexit-2.yml | valid-memcleanup | false | FALSE_MEMCLEANUP |
| c/memsafety/global-atexit-3.yml | valid-memcleanup | false | FALSE_MEMCLEANUP |
| c/memsafety/global-atexit.yml | valid-memcleanup | true | TRUE |
| c/memsafety-bftpd/bftpd_1.yml | valid-memcleanup | true | TRUE |
| c/list-ext-properties/960521-1_1-1.yml | valid-memsafety | false (valid-deref) | FALSE_DEREF |
| c/list-ext-properties/960521-1_1-2.yml | valid-memsafety | true | TRUE |
| c/list-ext-properties/960521-1_1-3.yml | valid-memsafety | false (valid-free) | FALSE_FREE |
| c/list-ext-properties/list-ext.yml | valid-memsafety | true | TIMEOUT |
| c/list-ext-properties/list-ext_1.yml | valid-memsafety | true | TIMEOUT |
| c/list-ext-properties/simple-ext-memcleanup.yml | valid-memcleanup | false | FALSE_MEMCLEANUP |
| c/list-ext3-properties/dll_nullified-1.yml | valid-memcleanup | false | FALSE_MEMCLEANUP |
| c/list-ext3-properties/sll_length_check-1.yml | valid-memcleanup | false | FALSE_MEMCLEANUP |
| c/list-ext3-properties/sll_nondet_insert-1.yml | valid-memcleanup | false | FALSE_MEMCLEANUP |
| c/list-ext3-properties/sll_of_sll_nondet_append-2.yml | valid-memcleanup | false | TIMEOUT |

Follow-up issues: none
