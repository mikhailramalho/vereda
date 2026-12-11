# Complete the reach-only import refresh for issue #1138

Main already contains source-text property inference and its regression tests
(2026-12-09). The original thirty-case description is therefore stale: twenty-three
failure fixtures were already updated. The remaining ordinary `assert` wrapper is
intentionally excluded by the requested no-assert rule.

The current conservative source audit finds 80 FUTURE/KNOWNBUG imports with a
recorded verdict different from EXPECT: six SUCCESSFUL, 31 UNKNOWN and 43 `none`.
The six false SUCCESSFUL cases are pointer_write_heap_fresh_shared_fail and
pointer_write_heap_root_{intrinsic,load,moved,stored,taken}_fail. Three sampled
cases give SUCCESSFUL without the property and FAILED with unreach-call.

Detection already blanks comments and literals, checks all copied C/header files,
requires a reach_error call rather than its declaration, and rejects assertion
APIs. A globally defined __VERIFIER_assert wrapper is ordinary code; an unresolved
builtin assertion prevents inference. Macros, assembler aliases, conflicting check
flags, explicit properties and unsupported requirements conservatively prevent
inference. This change retains those safeguards and the mixed-assertion tests.

There is no
import make/cmake target; the documented command is tests/import_esbmc.py followed
by the regression directory and optional suites. I ran the full import into
a scratch directory, then transferred its RUN flags to 57 existing imports, preserving
all local C source bytes and expectations. All 57 RUN directives match that full
rerun. This includes safe tests and UNKNOWN tests, which need the same property as
the six known wrong answers. No verifier semantics or C test bodies change.

Twelve imports also require ESBMC's “Disabling inductive step” log, which Vereda
does not print. Classify this alongside other ESBMC-only log expectations in the
importer and remove it from all twelve headers (ten overlap the property refresh).
An importer regression covers that translation. There are 59 changed imported tests.

The existing importer mark operation invokes tests/run.py with REGRESS_REMARK,
promotes passing FUTURE/KNOWNBUG cases and removes their stale verdict records.
It promoted 25 tests; 39 changed tests are now CORE and twenty retain their previous
FUTURE/KNOWNBUG modes. Tests with unsupported features remain tracked as such;
no new mechanism for those features belongs in this import correction.

No new C tests were added. As an additional native check, the six false-SUCCESSFUL
fixtures were built with clang -fsanitize=address,undefined. Five abort without
sanitizer diagnostics. The shared-allocation fixture requires a harness defining
__VERIFIER_nondet_int; choosing return 1 reaches its expected abort too. The harness
is temporary and is not part of any verification test.

The importer regression passed all nine groups. Both requested suite halves passed:
2,081 tests in 83.11 seconds and 2,080 tests in 110.34 seconds, zero failures
(three and two expected skips). All 59 final changed-test runs meet their modes:
39 pass, twenty skip; six have no verdict and one times out after 60 seconds.
No previously correct verdict worsened.

Follow-up issues: none; the imports still without a verdict need flags or features Vereda lacks, each already marked FUTURE with its Needs line.
