# Global constant index wrap disappears in clang

Issue #1447 was investigated on origin/main, commit
8b64fa29a5ba80955245f5e36e23ee84e0ccd346 (also the worktree HEAD).
The source is:

```c
int g[4]={5,5,5,5};
int main(void){ __VERIFIER_assert(g[0x4000000000000001UL] == 5); }
```

Clang 23.1.6, using `vereda.py` CLANG_FLAGS including `-g -O1
-Xclang -disable-llvm-passes`, emits this before Vereda loads or transforms it:

```llvm
@g = dso_local global [4 x i32] [i32 5, i32 5, i32 5, i32 5], align 16, !dbg !0

define dso_local i32 @main() #0 !dbg !16 {
entry:
  %0 = load i32, ptr getelementptr inbounds nuw (i8, ptr @g, i64 4), align 4, !dbg !19
  %cmp = icmp eq i32 %0, 5, !dbg !20
  %conv = zext i1 %cmp to i32, !dbg !20
  %call = call i32 (i32, ...) @__VERIFIER_assert(i32 noundef %conv), !dbg !21
  ret i32 0, !dbg !22
}

!19 = !DILocation(line: 1, column: 55, scope: !16)
```

The mathematical byte offset is `4611686018427387905 * 4 =
18446744073709551620`, which reduces to 4 modulo 2^64. The emitted GEP
indexes bytes, so its actual index 4 does not overflow. Neither the original
integer nor the multiplication remains in the IR. The debug location identifies
the source position; it does not encode the index expression. Clang also emits
an array-bounds warning, but a warning is not a semantic verification check.

Consequently, extending a GEP wrap check to constant expressions cannot detect
this example. The emitted address is indistinguishable from an ordinary access
to g[1]. Rejecting that IR based on its offset or wrap flags would reject valid
accesses too. Per the task decision rule, no implementation or regression test
is added. The unsound source-level SUCCESSFUL remains a known gap.

Options for a separate frontend change are to preserve source pointer arithmetic
before clang constant folding, or insert source-level bounds/pointer-overflow
checks before folding (evaluate clang sanitizer instrumentation and its property
coverage). A source/AST-aware frontend could also supply explicit index metadata
or checks. Re-reading source text from debug line/column information alone is
not a sound general reconstruction mechanism. Each option needs its own design
and tests rather than an IR heuristic.

The baseline verdict, native sanitizer result, build and requested suite results
are recorded in the task REPORT.md. No behavior changes are expected after these
documentation-only edits.

Follow-up issues: issue 1447 remains open for preserving or checking source constant index arithmetic before clang folds it.
