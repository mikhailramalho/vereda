# Additive memory leak flags

`--memory-leak-check` adds the valid-memcleanup leak obligation to the
ordinary `all` checks: every allocated heap object must be freed at main's
return, exit, _Exit, abort and failed assert. Adding
`--no-reachable-memory-leak` selects valid-memtrack instead: only an object
unreachable from the applicable roots is a leak. Both flags default off;
pointer checks do not enable them. Assertions and other checks remain on.
The modifier without the leak flag, and enabled flags with any non-all
property (including property-file selection), are errors.

The implementation reuses `leaks()`, its callers, the deferred exit graph,
and the exit-memory/arrival gates. The driver also enables the existing
memtrack preparation that preserves global pointer roots and memory
transfers. `untracked()` already supports the active frames at abort;
no new analysis or memory mechanism was required. A live local roots an
object there, and an overwritten local does not. Existing properties keep
their behavior: valid-memcleanup includes abnormal ends, valid-memsafety
excludes them. Both flag modes retain the existing forgotten-memory comment
and `memory-leak` property id. No additional CLI flag or heuristic was added.

Ten new C fixtures exercise 40 configurations at both pointer widths:
return, exit, abort, active abort roots, global roots, freed storage,
assertion plus leak under multi-property, default/pointer-only controls,
and invalid combinations. They pass. Baseline runs confirmed flag rejection
before implementation; a global-return control also caught the need for
the existing driver preparation gate. The CLI test's obsolete unsupported
leak-flag expectation now checks support and error exit codes.

All ten fixtures were compiled and run natively at host width with Clang
AddressSanitizer and UndefinedBehaviorSanitizer, under timeout. UBSan and
ASan with leak scanning disabled agree with the expected exits/SIGABRT and
report no sanitizer errors. Leak-enabled normal exits encounter a fatal
LeakSanitizer ptrace restriction, even for freed/empty controls, so native
leak detection could not be validated here. Abort never runs LeakSanitizer.

The exact Needs-line selection contains 77 imported files. Scratch copies
retain RUN lines, modes and expectations; only their selected Needs line is
emptied. Final `tests/run.py` results: zero harness passes, 65 failures and
12 skips (one timeout). All 65 failures are the unchanged FUTURE recorded
verdict guard (code 4); 56 new verdicts match the declared verdict, and 47
outputs also meet all textual expectations. Nine verdicts differ: five
unsupported pthread_create cases yield UNKNOWN; four produce FAILED where
SUCCESSFUL was expected (bounds, leak, invalid free, and overflow checks).
The other nine matching-verdict runs differ in expected diagnostic text.
Imported tests and the importer remain unchanged.

The single `ctest --test-dir build -L vereda -j2` run completed in 555.49
seconds: 2,791 passed, one known-bug skip (`path_facts_late_branch`), and
zero failures. All builds and verification used CPUs 50–59, with at most
two verifier processes.
