# Use assumptions for sibling claims on completed walks

A walk can finish with several safety checks that share the same path
condition. It can also test the same postcondition on different paths.
Asserting a disjunction asks the solver to combine all their cones before
it can return the first failure. Checking each under an assumption lets
it keep work on the shared part between queries.

Look for two distinct violations of the form `A && B` and `A && C`, in
either operand order, alongside a disjunctive violation. Check the
shape while the term graph is still available. This
exact identity check is a signal for query scheduling only. It proves
nothing and drops no claims. Identical violations already share one
query. For example, both exStbKey and github_1068 have 11 distinct
safety groups in a phase. Only exStbKey has such siblings.

Use the existing ordered assumption path on Bitwuzla for these final
incremental-BMC decisions. Keep the ordinary selection for resumable
walks, retained walk queries with first-claim probes, explicit solver
options, multi-property mode and other backends. Splitting siblings
alone does not enable parallel witness search. The same decision driver
handles conditional chain proofs, exact retries and model callbacks.

## Initial experiments using siblings alone

A local diagnostic used individual assumptions for every multi-group
safety phase and left unwinding phases alone. A second version also
asserted each UNSAT claim's negation, guarded by the chain literal when
applicable. The extra assertions increased user CPU seconds from 3.15
to 24.73 for rust_vec_push_i32 and from 6.14 to 10.88 for exStbKey.
They are omitted. The assumption diagnostic alone used 355,204 KiB
on rust_string_vec_zeroed_assert versus 274,852 KiB with the original
route. The structural test leaves this case on the original route.

## Matched runs

Release builds from 99704ec3d with LLVM 23.1.6, Rust 1.100.0, Camada
0.27 and Bitwuzla 0.11.1. Run the regression flags with a warm Rust
cache, VEREDA_TRACE_QUERIES=1 and 4 GiB address space. Pairs used
opposite orders on a shared machine. User CPU seconds exclude scheduling
delays and system time.

| Case | Base CPU s | Change CPU s | Verdict |
| --- | --- | --- | --- |
| 26_exStbKey | 30.11, 29.91 | 6.03, 5.90 | FAILED |
| rust_vec_push_i32 | 15.38, 15.39 | 2.98, 2.81 | SUCCESSFUL |
| 27_exStbFb | 2.16, 2.13 | 1.05, 1.05 | FAILED |
| github_1068 | 8.24, 8.55 | 8.41, 8.17 | UNKNOWN |
| rust_string_vec_zeroed_assert | 2.94, 3.01 | 2.97, 2.93 | FAILED |
| 23_picosat-846_01 | 14.68, 13.74 | 14.54, 14.23 | UNKNOWN |

exStbKey wall seconds fell from 41.78 and 33.84 to 10.21 and 8.31.
Its known failure stayed getRCInput.invalid-pointer-dereference.1 at
line 5131. The Rust vector fell from 19.57 and 18.92 to 4.91 and 4.51
seconds. Peak RSS in KiB fell from 752,404 to 464,212 and 322,504 to
152,452 respectively in the first pair. A separate instructions:u run
confirmed the two unchanged routes for github_1068 and the Rust string
within 0.005% of baseline instructions. PicoSAT changed only at the first
bound and had no clear wall time gain. The Rust string wall times were
noisy, including 4.82 to 9.92 seconds in one pair and 3.91 to 3.82 in
the instructions run.

With the final parallel-search guard, exStbKey and the Rust vector still
issued 13 and 86 assumption queries respectively. A third matched run
measured 94.84 to 17.26 and 52.72 to 8.32 billion retired user
instructions. Wall times were 28.93 to 6.21 and 14.82 to 3.41 seconds.
Three additional controls kept their query counts and verdicts. The
return_address second run passed, github_939 and the first 32_floppy
run failed as expected. All three instruction counts stayed within 0.2%
of baseline.

A diagnostic with a reach_error call in each branch, both guarded by
the same test on a second nondeterministic integer, reported the same
first check at both widths. The 32-bit and 64-bit witnesses matched
after removing timestamps and UUIDs. Explicit --incremental-solver,
--fresh-solver, --no-incremental-bmc and --multi-property retained their
query routes and failure verdicts. Of 503 focused regression tests, 502
passed and one existing FUTURE test skipped.

## Retain the joint query for conjunction-only batches

For a batch of guarded violations, the joint formula can factor
`(A && B) || (A && C)` into `A && (B || C)`. Splitting such claims can
lose useful preprocessing and force repeated proofs. The CI comparison
exposed seven regressions with conjunction-only batches. All three
observed wins also contained a violation that already combined alternative
paths with OR. Including that violation in the joint query introduces
alternatives beyond the common guard. Separate assumptions can keep
those alternatives out of the other proofs.

Use this distinction as a scheduling heuristic. Require both a shared
conjunct and a top-level disjunction among the safety claims. This trades
away potential wins on pure conjunctions. It preserves all obligations,
failure order and solver fallback paths. The choice uses no property
classes, function names or claim-count thresholds.

Local runs used the same flags as CI on base 99704ec3d, the initial
version and the revised scheduler. The last two columns give billions of
retired user instructions in a separate paired run. The seven cases
returned SUCCESSFUL and resumed the baseline query route.

| Case | Base wall s | Initial wall s | Base instructions | Revised instructions |
| --- | ---: | ---: | ---: | ---: |
| lib_pow | 0.60 | 13.32 | 1.7898 | 1.7902 |
| fmod_nondet | 14.72 | 43.85 | 46.9466 | 46.9470 |
| fmod_nondet --fp2bv | 12.01 | 43.05 | 39.5472 | 39.5469 |
| lib_logf_subnormal -m32 | 0.60 | 2.70 | 1.6373 | 1.6376 |
| lib_logf_subnormal -m64 | 0.60 | 2.80 | 1.6378 | 1.6377 |
| lib_strdup_long | 4.31 | 10.01 | 14.7054 | 14.7060 |
| github_10774_symbolic_fixedbv | 16.72 | 26.83 | 57.1725 | 57.1689 |

In the instruction runs the three shortest cases showed noisy wall times
of about 0.74 to 1.53 seconds. Serial repeats in both orders gave 0.60
to 0.70 seconds throughout. Peak RSS on lib_pow was 86,848 KiB on base,
300,924 on the initial version and 86,760 on the first serial repeat
with the revised version.

| Control | Base wall s | Revised wall s | Both |
| --- | ---: | ---: | --- |
| 26_exStbKey | 30.08 | 6.03 | FAILED |
| rust_vec_push_i32 | 14.86 | 3.03 | SUCCESSFUL |
| 27_exStbFb | 2.32 | 1.23 | FAILED |
| github_1068 | 8.03 | 8.03 | UNKNOWN |
| rust_string_vec_zeroed_assert | 3.22 | 3.12 | FAILED |

Extending the branch diagnostic with a disjunctive reach_error condition
before the two branches exercised the revised split. Both widths reported
the same first assertion as base and gave the same normalized witnesses.
The revised suite passed 509 tests with one existing FUTURE skip.

Follow-up issues: none
