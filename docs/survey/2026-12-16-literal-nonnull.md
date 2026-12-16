# Literal null stream checks (#1598)

Clang 23 emits a constant false branch for a null literal. The usual
comparison with null has already folded away, so the existing argument
lookup cannot associate the recovering UBSan handler with the call.

The handler descriptor still gives a one-based argument index. When the
handler rejoins the call directly and Vereda checks the same literal slot
at the same location, keep the call check alone. The slot matters because
a null stream and a null format can share one LLVM constant.

On main at `cca6b3aed` the fclose and fputs pair reported four failures,
and fprintf with two null arguments reported three. With the change each
test reports two on both ILP32 and LP64 under `--multi-property`. All
56 focused nonnull configurations passed.

Follow-up issues: none
