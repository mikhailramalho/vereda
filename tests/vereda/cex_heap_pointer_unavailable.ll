; An unavailable update disqualifies its holder for the whole function.
; RUN: --unwind 2 --force-malloc-success
; EXPECT-NOT: ^  q = p;$
; EXPECT: ^VERIFICATION FAILED$
source_filename = "cex_heap_pointer_unavailable.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
declare ptr @malloc(i64)
declare void @__VERIFIER_assert(i32)
define i32 @main() !dbg !4 {
entry:
  %p = call ptr @malloc(i64 4), !dbg !10
    #dbg_value(ptr %p, !7, !DIExpression(), !10)
  br label %next, !dbg !11
next:
    #dbg_value(ptr poison, !7, !DIExpression(), !11)
    #dbg_value(ptr %p, !8, !DIExpression(), !12)
  call void @__VERIFIER_assert(i32 0), !dbg !13
  ret i32 0, !dbg !13
}
!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}
!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "Vereda regression", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "cex_heap_pointer_unavailable.c", directory: ".")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 1, type: !5, scopeLine: 1, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !6)
!5 = !DISubroutineType(types: !{!9})
!6 = !{!7, !8}
!7 = !DILocalVariable(name: "p", scope: !4, file: !1, line: 2, type: !14)
!8 = !DILocalVariable(name: "q", scope: !4, file: !1, line: 4, type: !14)
!9 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!10 = !DILocation(line: 2, column: 3, scope: !4)
!11 = !DILocation(line: 3, column: 3, scope: !4)
!12 = !DILocation(line: 4, column: 3, scope: !4)
!13 = !DILocation(line: 5, column: 3, scope: !4)
!14 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: !9, size: 64)
