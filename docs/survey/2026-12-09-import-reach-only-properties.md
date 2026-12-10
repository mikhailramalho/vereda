# Import reach-only failure properties

ESBMC treats reach_error calls as violations by default. Vereda walks a
user-defined reach_error normally unless unreach-call is selected, so these
imports previously reported SUCCESSFUL instead of FAILED.

The importer now selects unreach-call for direct reach_error-only sources.
Mixed assertions, unresolved assertion builtins, asm aliases, macros and
explicit conflicting check/property intent prevent inference. Existing
unsupported requirements and entry selections are preserved. No C source or
verifier semantics change.

Twenty-three imports now pass as CORE with FAILED instead of SUCCESSFUL.
Their copied source bytes and other flags are unchanged. The importer tests
pass eight grouped cases, including real direct, mixed, asm-alias and macro
assertion runs; all 21 configuration tests pass.

Issue #1138 remains open. Six fixtures still require the ESBMC-only
"Disabling inductive step" message and are left unchanged FUTURE:
- `pointer_write_heap_fresh_shared_fail`
- `pointer_write_heap_root_intrinsic_fail`
- `pointer_write_heap_root_load_fail`
- `pointer_write_heap_root_moved_fail`
- `pointer_write_heap_root_stored_fail`
- `pointer_write_heap_root_taken_fail`

The ordinary assert-wrapper fixture
`pointer_write_heap_root_reassigned_after_read_fail` also remains unchanged
FUTURE; ordinary assert wrappers are deliberately outside this inference.

The nested importer fixtures clear REGRESS_STATS before invoking the runner.
Otherwise their temporary names enter CI statistics and the benchmark job tries
to rerun deleted files. All eight tests pass with suite statistics enabled and
produce no nested statistics entries.
