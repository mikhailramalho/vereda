# Dead stack pairs

The dead-array summary records object ids i for which E(i) implies
select(D,i), where E is the immutable allocation-existence predicate.
It is cached by immutable array term, independently of allocation snapshots.
Object rollback clears the cache because an id may then be assigned a new
existence predicate.

The existence-relative term cache was chosen over another per-State map: it
recovers the branch information from the existing exact dead arrays and
allocation guards without adding a second lifetime representation to every
write, state copy and merge. Only placement consumes the summary; lifetime
reads and the dead arrays themselves keep their existing semantics.

For a constant-index store, replay the most recent write: true establishes
membership, while any other value removes membership. An unknown-index true
store preserves existing members; any other unknown-index write invalidates
the earlier summary. Unrecognised arrays contribute no members. Stores are
walked iteratively and replayed oldest first, so repeated writes retain their
last value. Object ids beyond the current allocation table are ignored; they
cannot name an existing allocation or establish a future member.

For D = ite(c,A,B), a member present in both summaries survives. A member
present only in A survives if E(i) implies c; one present only in B survives
if E(i) implies not c. The existing syntactic implication checker proves
these implications conservatively. Failure to prove one retains the old
constraint. This extends intersection across branches without inventing
lifetimes or discarding conditional live objects.

A stack separation assertion has antecedent containing E(older) and
not select(D,older). Every skipped assertion therefore has an unsatisfiable
antecedent. Removing it preserves the formula for every interpretation of
all symbols, including arbitrary stack layouts. This argument also covers
store chains deeper than the select simplifier's limit; byte equality is
not required once a previously explicit tautology disappears. The original
allocation snapshot and its deadThrough boundary remain authoritative.

## Scaling

The synthetic calls a callee with two VLAs under a nondeterministic branch,
observes their numeric addresses, and checks their initialized bytes. Both
sides use the same source revision, compiler and model bitcode. The baseline links
the original memory translation unit ahead of the otherwise unchanged
archive; no executable was copied away from its models. Times are guides
on a shared machine, under a fixed verifier address-space limit.

| N | Before walk s | After walk s | Before walk peak MB | After walk peak MB |
|---|---:|---:|---:|---:|
| 256 | 2.426 | 0.114 | 134 | 49 |
| 512 | 11.025 | 0.117 | 367 | 54 |
| 1024 | 52.765 | 0.609 | 1257 | 72 |
| 2048 | 209.138 | 1.533 | 4946 | 104 |

All eight runs returned TRUE. The live-range numeric non-overlap regression
separately retains live stack pairs, and the dangling-read twin returns
FALSE_DEREF. All three regressions pass at both pointer widths. Native
ASan/UBSan runs, with leak detection on, agree: both safe programs exit
cleanly and the FAILED twin diagnoses stack use after return.


## Controls and Hacl

| Control | Before wall s | After wall s | Before walk s | After walk s | Verdict |
|---|---:|---:|---:|---:|---|
| 32_floppy.c.ll | 144.446 | 144.212 | 30.754 | 34.693 | FAILED on both |
| 27_exStbFb.c.ll | 4.869 | 4.415 | 1.296 total | 1.437 total | FAILED on both |

The no-overflow Hacl_Bignum256_arithmetic_fixed k=3 measurement
on main at d61958235 is 0.085 s before and 0.047 s after for the final
walk (21 objects), UNKNOWN on both sides. This uses the normal wrapper,
64-bit architecture, the no-overflow property and max-k-step 3. At that
bound the walk stops at the four-iteration bn_get_top_index helper loop.
It does not reproduce the earlier b65ec63 measurement of 131 seconds
and 5,294 placements. A supplemental same-task k=7 run still cuts before
the large case: 0.326 versus 0.522 seconds, 59 objects, UNKNOWN on both.
These tiny walks do not establish a Hacl placement speedup. Dump-only
measurements were also tried but are not used as the normal incremental
walk comparison. No large Hacl improvement is claimed from these results.

The 60-second wrapper sample uses the 40 named YAML tasks, each task's
valid-memsafety property and LP64 model: 28 expected true and 12 expected
false. It returns 39 timeouts and one UNKNOWN; there are no completed
TRUE/FALSE answers to compare with the expected labels. The UNKNOWN is
Hacl_Hash_SHA3_256_stream_dynamic, refusing a symbolic-size copy into an
unaligned or mixed-size object. Thus the sample remains inconclusive for
its expected labels. Each verifier has an address-space limit and each
wrapper attempt has a 60-second kill timeout, with at most three verifiers
active outside CTest.

| Task YAML | Expected valid-memsafety | Observed |
|---|---|---|
| Hacl_Bignum256_32_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum256_32_arithmetic_dynamic_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum256_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum256_arithmetic_dynamic_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum256_arithmetic_fixed_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum256_arithmetic_fixed.yml | true | TIMEOUT |
| Hacl_Bignum32_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum32_arithmetic_fixed.yml | true | TIMEOUT |
| Hacl_Bignum4096_32_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum4096_32_arithmetic_dynamic_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum4096_32_arithmetic_fixed.yml | true | TIMEOUT |
| Hacl_Bignum4096_32_arithmetic_fixed_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum4096_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum4096_arithmetic_dynamic_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum4096_arithmetic_fixed.yml | true | TIMEOUT |
| Hacl_Bignum4096_arithmetic_fixed_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum64_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum64_arithmetic_fixed_memtrack.yml | false | TIMEOUT |
| Hacl_Hash_SHA3_256_stream_dynamic.yml | true | UNKNOWN |
| Hacl_Ed25519_verify_dynamic.yml | true | TIMEOUT |
| Hacl_Hash_SHA3_256_stream_fixed.yml | true | TIMEOUT |
| Hacl_Hash_SHA3_sha3_256_dynamic.yml | true | TIMEOUT |
| Hacl_MAC_Poly1305_mac_dynamic.yml | true | TIMEOUT |
| Hacl_P256_ecdsa_nohash_fixed.yml | true | TIMEOUT |
| Hacl_P256_ecdsa_sha256_fixed.yml | true | TIMEOUT |
| Hacl_P256_ecdsa_sha384_fixed.yml | true | TIMEOUT |
| Hacl_P256_ecdsa_sha512_fixed.yml | true | TIMEOUT |
| Hacl_P256_fixed.yml | true | TIMEOUT |
| Hacl_Streaming_HMAC_SHA1_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum256_32_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum256_32_arithmetic_dynamic_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum256_32_arithmetic_fixed.yml | true | TIMEOUT |
| Hacl_Bignum256_32_arithmetic_fixed_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum256_arithmetic_dynamic_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum256_arithmetic_fixed.yml | true | TIMEOUT |
| Hacl_Bignum256_arithmetic_fixed_memtrack.yml | false | TIMEOUT |
| Hacl_Bignum32_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Bignum64_arithmetic_dynamic.yml | true | TIMEOUT |
| Hacl_Hash_SHA3_sha3_256_dynamic.yml | true | TIMEOUT |
| Hacl_Hash_SHA3_shake256_dynamic.yml | true | TIMEOUT |

## Regression validation

The three new regressions pass on the baseline and the new binary at both
pointer widths. The numeric live-range test checks that live VLAs remain
disjoint; the failed twin keeps a pointer to a returned local and must
give an expired-stack dereference. The safe scaling regression observes
addresses through volatile storage so placement is exercised even when its
initialized-byte checks fold away.

Guard mutation passes: 22 mutations, zero unnoticed or invalid. The
prescribed two 295-second CTest halves do not finish on this shared machine;
uncompleted configurations are resumed in bounded batches. The native SC
aggregate compiles 410 sanitizer executables and exercises six marked
blocking cases. Its 240-second whole-test timeout expired during the
parallel run on the loaded machine; it is unrelated to this change and
passes when run alone.

Final full-label coverage across these runs is 9,357 configurations:
9,230 passed and 127 skipped (123 FUTURE, four KNOWNBUG), with no unresolved
failures or unrun configurations. No CORE configuration was skipped. The
separate native aggregate passes in 218.89 seconds; its CTest summary is
`100% tests passed, 0 tests failed out of 1`. The parallel batch had one
native timeout; the separate run resolves it. This is complete inventory
coverage across bounded runs, not a claim that either initial half finished
within 295 seconds.

Follow-up issues: none
