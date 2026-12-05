# Check LOCK where it executes

The inline-asm normalizer erased LOCK before matching a template. Invalid
forms could therefore acquire ordinary sequential semantics, including a
LOCK SETE hidden after an otherwise supported memory INC.

The loader associates each active LOCK with its next instruction, across
labels and ignored metadata sections. Only supported memory forms pass;
unsupported widths and templates remain conservative refusals. A marker
call before the unchanged assembly reports UNKNOWN only when reached,
with the source location. The walker recognizes __vereda_unsupported_lock
by name, following the existing unsupported-longjmp convention.

Earlier versions used a module registry and per-walk identity cache.
Review removed both, their loader API and registry-specific tests in favor
of that existing convention. The rejected designs remain in Git history;
#945 retains the unresolved historical timing-attribution question.

Native ILP32/LP64 controls confirm seven invalid forms execute SIGILL,
while valid locked memory operations and pointer exchanges succeed.
The current verifier passes 44 focused assembly tests, 2080 own tests
(with three existing skips), and eight active imported atomic tests.

The kernel comparison uses the same 725 modules as #947. Prepared IR is
identical in 724 pairs. In cfi_cmdset_0001, markers precede two byte-sized
operations through i64 memory views that the atomic lowerer already did
not support. The original assembly is unchanged. Both bounded runs report
UNKNOWN at an earlier global alias, so this supplies compatibility evidence
rather than a new answer or reached-marker claim.

These checks are not performance measurements. #943 uses this common gate
instead of a second per-CPU LOCK check; merge this prerequisite first.

Follow-up issues: #945.
