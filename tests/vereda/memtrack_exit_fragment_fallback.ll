; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; A pointer fragment keeps the conservative roots for its variable.
declare ptr @malloc(i64)
declare void @free(ptr)
declare void @exit(i32) noreturn
define i32 @main() !dbg !2 {
  %p = call ptr @malloc(i64 4), !dbg !9
    #dbg_value(ptr %p, !8, !DIExpression(), !9)
    #dbg_value(ptr null, !8, !DIExpression(DW_OP_LLVM_fragment, 0, 32), !9)
  call void @exit(i32 0), !dbg !9
  unreachable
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
!8 = !DILocalVariable(name: "p", scope: !2, file: !1, line: 1, type: !7)
!9 = !DILocation(line: 1, column: 1, scope: !2)
!10 = !DILocalVariable(name: "q", scope: !2, file: !1, line: 2, type: !7)
