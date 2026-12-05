; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; A record before its own definition cannot retire an earlier root using
; a stale binding from the preceding invocation of the same function.
declare ptr @malloc(i64)
declare void @free(ptr)
declare void @exit(i32) noreturn
define void @f(i1 %stop) noinline !dbg !12 {
  %old = call ptr @malloc(i64 4), !dbg !13
    #dbg_value(ptr %old, !8, !DIExpression(), !13)
    #dbg_value(ptr %new, !8, !DIExpression(), !13)
  %new = call ptr @malloc(i64 4), !dbg !13
  call void @free(ptr %new), !dbg !13
  br i1 %stop, label %end, label %back
end:
  call void @exit(i32 0), !dbg !13
  unreachable
back:
  call void @free(ptr %old), !dbg !13
  ret void
}
define i32 @main() !dbg !2 {
  call void @f(i1 false), !dbg !9
  call void @f(i1 true), !dbg !9
  ret i32 0
}
!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!4}
!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "regression", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "roots.c", directory: ".")
!2 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 1, type: !3, scopeLine: 1, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !5)
!3 = !DISubroutineType(types: !5)
!4 = !{i32 2, !"Debug Info Version", i32 3}
!5 = !{}
!6 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!7 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: !6, size: 64)
!8 = !DILocalVariable(name: "p", scope: !12, file: !1, line: 1, type: !7)
!9 = !DILocation(line: 1, column: 1, scope: !2)
!10 = !DILocalVariable(name: "q", scope: !2, file: !1, line: 2, type: !7)
!12 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 2, type: !3, scopeLine: 2, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !5)
!13 = !DILocation(line: 3, column: 1, scope: !12)
