# Nonnull checks in the inductive step

Issue #1148 arose from the host declaration of `fscanf`. Two different
calls can represent the same contract. The distinction matters for loops
checked with `--ub-uninit-check`.

* For an IR contract, `checkNonnull` emits a declaration of
  `void __vereda_check_nonnull(ptr)`. There is no C or IR body. The
  inaccessible-memory annotation keeps the check observable to LLVM.
  The walker compares the pointer value with null without loading its
  pointee. The induction call audit has explicitly admitted this helper
  since #1103, and the write analysis already classifies it as a check.
* For a source annotation, Clang can branch on a null argument and call
  `__ubsan_handle_nonnull_arg` on the failing edge. IR preparation keeps
  the branch and replaces the diagnostic descriptor with a null pointer.
  The walker treats reaching the handler as a definite null violation.
  The generic external-call rule could admit the declaration but charge
  it with external writes. That can disable induction with initialization
  checking because external havoc cannot preserve conditional initialization.

Both paths record a null-dereference claim under the current guard when
pointer checks count. A symbolic check leaves the guard unchanged. A
definitely null argument ends the path only after the claim is recorded
in single-property mode. Multi-property mode continues, and a disabled
check leaves the guard unchanged. Neither path learns a symbolic nonnull
assumption, reads the descriptor, stores through the argument or havocs
memory. The two audit changes classify the bodyless Clang handler with the
existing check helpers. A definition still goes through body analysis.
The inductive walker executes the check, and the enclosing I/O call keeps
its own write analysis, including conversion targets.

The two target widths use the real host header in the scanf regressions.
The later-null printf test requires an inconclusive first step and a
reachable null-format failure. A separate annotated function isolates
the Clang handler under initialization checking, without an I/O call whose
own writes would independently disable the step.

On main (`342214651`), four reachable loops calling `printf`, `fprintf`
with `stderr`, `fscanf` with `stdin`, or `fputs` with a varying string and
`stdout` all proved by induction. Each loop advanced its counter by zero
or one and asserted the final value after exit. None hit a helper refusal.

**0 of the 60 sampled tasks can reach this refusal from their entry point,
both before #1611 (`d2e0cc98c`) and after it (`2ca8c07d5`).** All 60
neural-network sources contain a loop calling `fscanf` in
`k2c_read_array`. Each source has a declaration and a definition of that
reader, with no call from the benchmark. In addition, the unreach-call
property disables both forms of nonnull instrumentation on both revisions.
The zero is an entry-point reachability count. The paired 60-second
benchmark measurement was incomplete at reporting time.

With initialization checking enabled, the isolated annotated-function
regression reproduced the external-call refusal on main at both widths.
After the change its first inductive step is inconclusive, and the base
case reports the later null argument. The two safe stdio regressions
already proved on main.

Follow-up issues: none.
