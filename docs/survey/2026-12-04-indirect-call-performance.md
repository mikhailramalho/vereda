# Retained callback loads make indirect-call checks expensive

Issue #824, PR #838. Baseline ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4;
PR source 3a703a93250bfc7d587bcc9be0b5b97150453894. Both binaries use
RelWithDebInfo, LLVM 23.1.6, camada 0.27 and mimalloc 3.7.0.

A fresh sequential pair on physical CPU 20 reproduces the CI regression
with unchanged esbmc-unix2/26_exStbKey and its --max-k-step 8 RUN flag:
main takes 3.10 seconds and 238920 KiB peak RSS; the PR takes 82.28 seconds
and 1597052 KiB. Both return FAILED. CI reported 1.94 to 49.88 seconds
and 236 to 1568 MB. These local timings are loaded-host observations,
not substitutes for the independent CI benchmark.

Main's prepared IR discards four function-pointer loads after lowering
calls whose targets have no compatible defined function. The PR must retain
those values to validate their targets. The fields are Release,
CreateInputEventBuffer, WaitForEvent and GetEvent. The new field accesses
also receive bounds checks. Target classification considers approximately
209 candidate object IDs out of 214 objects in the diagnostic walk.

The old main first reports a NULL access at source line 480; the PR first
reports an array-bounds failure for the callback field at line 467. These
are exStbKey source line directives, not physical preprocessed-file lines.
Opaque interface creation need not initialize eventBuffer, and the fixture
is KNOWNBUG. No actual source-program bug is established by these models.

## New experiments

Every completed run used a 200-second wall limit and 6 GB address-space
limit. Builds used CPUs 20-29 and 60-69, at most ten workers, separately
from timed runs. Unless stated otherwise, timings use the unchanged RUN
flags, serial head/main pairs on CPU 20, with the head first.

| Variant | Head wall, s | Main wall, s | Head peak RSS, KiB |
| --- | ---: | ---: | ---: |
| Original PR | 82.28 | 3.10 | 1597052 |
| Avoid integer recovery for check-only pointer loads | 48.25 | 3.10 | 1212500 |
| Group access candidates by object size | 151.84 | 3.10 | 1709328 |
| Compact consecutive object IDs into intervals | 159.05 | 3.61 | 1674424 |
| Diagnostic: access checks only | 38.94 | 3.10 | 760680 |

The first candidate leaves integer-provenance addresses raw only when a
load's sole users are call-check helpers; ordinary pointer uses retain
normal recovery. It improves this case relative to the original PR but
still leaves a large regression. Grouping equal sizes removes the symbolic
size-array lookup from access checks. Compact ID intervals replace long
disjunctions of equality tests in code classification. Both alternative
encodings are slower here and are rejected.

The last row is diagnostic, not a possible implementation. It retains the
four field-load access checks but omits their value construction and call
predicates. This still incurs a 38.94-second run. Its two walk times are
0.262 and 0.375 seconds, and its solve times are 1.974 and 36.058 seconds.
The retained access checks themselves expose an expensive query, independent
of the omitted target-value and code-classification expressions. The costs
are not additive: these experiments do not assign a fixed share of the
original 82.28 seconds to each expression family.

Refreshing the original PR solver between bounds takes 104.19 seconds.
A separate fixed --unwind 2 run on CPU 21 takes 55.65 seconds. These both
retain FAILED and roughly 1.59 million KiB RSS. The fixed-bound mode is a
different configuration, not an equivalent performance comparison with the
imported incremental RUN. Neither is an effective workaround.

## Decision

All experiments are removed. The original production source is restored,
all targets rebuilt, and all 32 focused fnptr/memory_addresses tests pass.
No new production fix is proposed, and the performance bench remains a
merge blocker. The full suite and eighteen-case matrix are not repeated
for rejected candidates. The original PR's earlier successful guardrail
screen does not negate this imported-test regression.

Follow-up issues: #824 (unresolved indirect-call performance).

## Review: remove disabled instrumentation before optimization

Call lowering now receives the effective pointer-check policy from ir::load,
including its early longjmp path and later library-model path. When checks
are disabled or the property filters them out, no call-check helper is
inserted and otherwise unused callback loads can be eliminated normally.
The IR integration regression covers plain calls, longjmp and model atexit
callbacks, and requires default checks to remain present. It fails against
the old PR on the disabled-pointer configuration and passes after the fix.
This addresses instrumentation overhead in disabled/filtered modes only;
the default-mode key-input regression above remains a merge blocker. The
original eighteen-case unreach-call screen did not exercise target validation.
