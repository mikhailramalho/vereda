; int z[2][m][n] in an object of 120 bytes with neither length in the
; trace: one length cannot follow from the size without the other, so the
; store to z[1][2][4] gives no line (#573).
; EXPECT: ^VERIFICATION FAILED$
; EXPECT-NOT: ^  z\[
declare i32 @__VERIFIER_nondet_int()
declare void @__VERIFIER_assert(i32)

define i32 @main() !dbg !5 {
  %z = alloca [30 x i32], align 16
    #dbg_declare(ptr %z, !9, !DIExpression(), !15)
  %k = call i32 @__VERIFIER_nondet_int()
  %p = getelementptr i8, ptr %z, i64 116
  store i32 %k, ptr %p, align 4, !dbg !15
  %c = icmp ne i32 %k, 5
  %b = zext i1 %c to i32
  call void @__VERIFIER_assert(i32 %b), !dbg !17
  ret i32 0
}

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!3, !4}
!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, emissionKind: FullDebug)
!1 = !DIFile(filename: "vla.c", directory: "/")
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = !{i32 7, !"Dwarf Version", i32 5}
!5 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 1, type: !6, spFlags: DISPFlagDefinition, unit: !0)
!6 = !DISubroutineType(types: !7)
!7 = !{!8}
!8 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!9 = !DILocalVariable(name: "z", scope: !5, file: !1, line: 3, type: !10)
!10 = !DICompositeType(tag: DW_TAG_array_type, baseType: !8, elements: !11)
!11 = !{!12, !13, !18}
!12 = !DISubrange(count: 2)
!13 = !DISubrange(count: !14)
!14 = !DILocalVariable(name: "__vla_expr0", scope: !5, type: !16, flags: DIFlagArtificial)
!15 = !DILocation(line: 4, column: 11, scope: !5)
!16 = !DIBasicType(name: "unsigned long", size: 64, encoding: DW_ATE_unsigned)
!17 = !DILocation(line: 5, column: 3, scope: !5)
!18 = !DISubrange(count: !19)
!19 = !DILocalVariable(name: "__vla_expr1", scope: !5, type: !16, flags: DIFlagArtificial)
