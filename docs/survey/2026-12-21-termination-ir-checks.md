# Shared IR checks for termination

The loader and walker audit a program before and after IR preparation.
They now share the opcode and builtin checks for exact recurrence.
Memory, lifetime, overflow and call-body checks remain at their original
stages. Ranking and the termination proof copy reuse the scalar operand
and opcode checks. All four require constant, in-range shift amounts.

| Caller | Division and remainder | Declaration policy |
| --- | --- | --- |
| Recurrence audits | Constant nonzero divisor, exclude signed -1 and exact division | Check the actual nondeterministic call and declared result. Check both sides of assume. |
| Ranking | Signed division with a safe constant divisor after poison flags are stripped | C calls without bundles. No fixed nondeterministic parameters. Exact assume function type. |
| Optimized proof copy | None | Exact nonvariadic C nondeterministic declarations returning integers. Only trusted assume intrinsics survive conversion. |

The sentinel audit also permits a nondeterministic pointer. Switch remains
specific to recurrence. A new control checks that adding an integer
nondeterministic call to an assumption proof preserves it while a void
call with the same name prefix blocks optimization.

Four pass pipelines now instantiate their own set of cross-registered
LLVM managers. Each set stays at a stable address and retains the original
construction and destruction order. The function-only setup for reducing
irreducible control flow still registers just the analyses it needs.

## Comparison with 4b0b214ee

The production changes remove 84 lines net. For each of the i386 and
x86-64 Clang data layouts, varied the discarded operation in
termination_lasso_total_div.ll across 65 shifts, divisions, remainders,
exact flags and verifier call signatures. With --property termination
--unwind 4, both binaries returned FALSE_TERMINATION on 35 and UNKNOWN
on 30 per layout. All 130 paired verdicts and exit statuses matched.

Follow-up issues: none
