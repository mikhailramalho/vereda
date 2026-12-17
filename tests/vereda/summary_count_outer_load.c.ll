; ModuleID = '../tests/vereda/summary_count_outer_load.c'
source_filename = "../tests/vereda/summary_count_outer_load.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@a = dso_local global [10 x i32] zeroinitializer, align 16, !dbg !0
@.src = private unnamed_addr constant [43 x i8] c"../tests/vereda/summary_count_outer_load.c\00", align 1
@0 = private unnamed_addr constant { i16, i16, [10 x i8] } { i16 -1, i16 0, [10 x i8] c"'int[10]'\00" }
@1 = private unnamed_addr constant { i16, i16, [15 x i8] } { i16 0, i16 10, [15 x i8] c"'unsigned int'\00" }

; Function Attrs: nounwind uwtable
define dso_local i32 @main() #0 !dbg !15 {
entry:
  %retval = alloca i32, align 4
  %n = alloca i32, align 4
  %i = alloca i32, align 4
  %j = alloca i32, align 4
  %m = alloca i32, align 4
  store i32 0, ptr %retval, align 4
  call void @llvm.lifetime.start.p0(ptr %n) #4, !dbg !27
    #dbg_declare(ptr %n, !19, !DIExpression(), !28)
  %call = call i32 @__VERIFIER_nondet_uint(), !dbg !29
  store i32 %call, ptr %n, align 4, !dbg !30
  call void @llvm.lifetime.start.p0(ptr %i) #4, !dbg !27
    #dbg_declare(ptr %i, !21, !DIExpression(), !31)
  call void @llvm.lifetime.start.p0(ptr %j) #4, !dbg !27
    #dbg_declare(ptr %j, !22, !DIExpression(), !32)
  store i32 0, ptr %i, align 4, !dbg !33
  br label %for.cond, !dbg !34

for.cond:                                         ; preds = %for.inc4, %entry
  %0 = load i32, ptr %i, align 4, !dbg !35
  %1 = load i32, ptr %n, align 4, !dbg !36
  %cmp = icmp ult i32 %0, %1, !dbg !37
  br i1 %cmp, label %for.body, label %for.end6, !dbg !38

for.body:                                         ; preds = %for.cond
  call void @llvm.lifetime.start.p0(ptr %m) #4, !dbg !39
    #dbg_declare(ptr %m, !23, !DIExpression(), !40)
  %2 = load i32, ptr %i, align 4, !dbg !41
  %3 = zext i32 %2 to i64, !dbg !42, !nosanitize !43
  %4 = icmp ult i64 %3, 10, !dbg !42, !nosanitize !43
  br i1 %4, label %cont, label %trap, !dbg !42, !prof !44, !nosanitize !43

trap:                                             ; preds = %for.body
  call void @llvm.ubsantrap(i8 18) #5, !dbg !42, !nosanitize !43
  unreachable, !dbg !42, !nosanitize !43

cont:                                             ; preds = %for.body
  %idxprom = zext i32 %2 to i64, !dbg !42
  %arrayidx = getelementptr inbounds nuw [10 x i32], ptr @a, i64 0, i64 %idxprom, !dbg !42
  %5 = load i32, ptr %arrayidx, align 4, !dbg !45
  store i32 %5, ptr %m, align 4, !dbg !46
  store i32 0, ptr %j, align 4, !dbg !47
  br label %for.cond1, !dbg !49

for.cond1:                                        ; preds = %for.inc, %cont
  %6 = load i32, ptr %j, align 4, !dbg !50
  %7 = load i32, ptr %m, align 4, !dbg !52
  %cmp2 = icmp ult i32 %6, %7, !dbg !53
  br i1 %cmp2, label %for.body3, label %for.end, !dbg !54

for.body3:                                        ; preds = %for.cond1
  br label %for.inc, !dbg !55

for.inc:                                          ; preds = %for.body3
  %8 = load i32, ptr %j, align 4, !dbg !56
  %inc = add i32 %8, 1, !dbg !57
  store i32 %inc, ptr %j, align 4, !dbg !58
  br label %for.cond1, !dbg !59, !llvm.loop !60

for.end:                                          ; preds = %for.cond1
  call void @llvm.lifetime.end.p0(ptr %m) #4, !dbg !64
  br label %for.inc4, !dbg !65

for.inc4:                                         ; preds = %for.end
  %9 = load i32, ptr %i, align 4, !dbg !66
  %inc5 = add i32 %9, 1, !dbg !67
  store i32 %inc5, ptr %i, align 4, !dbg !68
  br label %for.cond, !dbg !69, !llvm.loop !70

for.end6:                                         ; preds = %for.cond
  call void @llvm.lifetime.end.p0(ptr %j) #4, !dbg !73
  call void @llvm.lifetime.end.p0(ptr %i) #4, !dbg !73
  call void @llvm.lifetime.end.p0(ptr %n) #4, !dbg !73
  ret i32 0, !dbg !74
}

; Function Attrs: nocallback nofree nosync nounwind willreturn memory(argmem: readwrite)
declare void @llvm.lifetime.start.p0(ptr captures(none)) #1

declare !dbg !75 i32 @__VERIFIER_nondet_uint() #2

; Function Attrs: cold noreturn nounwind memory(inaccessiblemem: write)
declare void @llvm.ubsantrap(i8 immarg) #3

; Function Attrs: nocallback nofree nosync nounwind willreturn memory(argmem: readwrite)
declare void @llvm.lifetime.end.p0(ptr captures(none)) #1

attributes #0 = { nounwind uwtable "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { nocallback nofree nosync nounwind willreturn memory(argmem: readwrite) }
attributes #2 = { "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #3 = { cold noreturn nounwind memory(inaccessiblemem: write) }
attributes #4 = { nounwind }
attributes #5 = { nomerge noreturn nounwind }

!llvm.dbg.cu = !{!2}
!llvm.module.flags = !{!9, !10, !11, !12, !13}
!llvm.ident = !{!14}

!0 = !DIGlobalVariableExpression(var: !1, expr: !DIExpression())
!1 = distinct !DIGlobalVariable(name: "a", scope: !2, file: !3, line: 9, type: !5, isLocal: false, isDefinition: true)
!2 = distinct !DICompileUnit(language: DW_LANG_C11, file: !3, producer: "clang version 23.1.6 (https://github.com/llvm/llvm-project 5b10d2d74929eae78912771222c9855af97496f4)", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug, globals: !4, splitDebugInlining: false, nameTableKind: None)
!3 = !DIFile(filename: "../tests/vereda/summary_count_outer_load.c", directory: "/home/mgadelha/tools/vereda-tmp/wt/c-1903/build-scratch", checksumkind: CSK_MD5, checksum: "8242edaf6a358f453206c10a35f38611")
!4 = !{!0}
!5 = !DICompositeType(tag: DW_TAG_array_type, baseType: !6, size: 320, elements: !7)
!6 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!7 = !{!8}
!8 = !DISubrange(count: 10)
!9 = !{i32 7, !"Dwarf Version", i32 5}
!10 = !{i32 2, !"Debug Info Version", i32 3}
!11 = !{i32 8, !"PIC Level", i32 2}
!12 = !{i32 7, !"PIE Level", i32 2}
!13 = !{i32 7, !"uwtable", i32 2}
!14 = !{!"clang version 23.1.6 (https://github.com/llvm/llvm-project 5b10d2d74929eae78912771222c9855af97496f4)"}
!15 = distinct !DISubprogram(name: "main", scope: !3, file: !3, line: 10, type: !16, scopeLine: 10, flags: DIFlagPrototyped | DIFlagAllCallsDescribed, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !2, retainedNodes: !18, keyInstructions: true)
!16 = !DISubroutineType(types: !17)
!17 = !{!6}
!18 = !{!19, !21, !22, !23}
!19 = !DILocalVariable(name: "n", scope: !15, file: !3, line: 11, type: !20)
!20 = !DIBasicType(name: "unsigned int", size: 32, encoding: DW_ATE_unsigned)
!21 = !DILocalVariable(name: "i", scope: !15, file: !3, line: 11, type: !20)
!22 = !DILocalVariable(name: "j", scope: !15, file: !3, line: 11, type: !20)
!23 = !DILocalVariable(name: "m", scope: !24, file: !3, line: 13, type: !20)
!24 = distinct !DILexicalBlock(scope: !25, file: !3, line: 12, column: 27)
!25 = distinct !DILexicalBlock(scope: !26, file: !3, line: 12, column: 3)
!26 = distinct !DILexicalBlock(scope: !15, file: !3, line: 12, column: 3)
!27 = !DILocation(line: 11, column: 3, scope: !15)
!28 = !DILocation(line: 11, column: 12, scope: !15)
!29 = !DILocation(line: 11, column: 16, scope: !15, atomGroup: 1, atomRank: 2)
!30 = !DILocation(line: 11, column: 12, scope: !15, atomGroup: 1, atomRank: 1)
!31 = !DILocation(line: 11, column: 42, scope: !15)
!32 = !DILocation(line: 11, column: 45, scope: !15)
!33 = !DILocation(line: 12, column: 10, scope: !26, atomGroup: 2, atomRank: 1)
!34 = !DILocation(line: 12, column: 8, scope: !26)
!35 = !DILocation(line: 12, column: 15, scope: !25)
!36 = !DILocation(line: 12, column: 19, scope: !25)
!37 = !DILocation(line: 12, column: 17, scope: !25, atomGroup: 3, atomRank: 1)
!38 = !DILocation(line: 12, column: 3, scope: !26, atomGroup: 4, atomRank: 1)
!39 = !DILocation(line: 13, column: 5, scope: !24)
!40 = !DILocation(line: 13, column: 14, scope: !24)
!41 = !DILocation(line: 13, column: 20, scope: !24)
!42 = !DILocation(line: 13, column: 18, scope: !24)
!43 = !{}
!44 = !{!"branch_weights", i32 1048575, i32 1}
!45 = !DILocation(line: 13, column: 18, scope: !24, atomGroup: 5, atomRank: 2)
!46 = !DILocation(line: 13, column: 14, scope: !24, atomGroup: 5, atomRank: 1)
!47 = !DILocation(line: 14, column: 12, scope: !48, atomGroup: 6, atomRank: 1)
!48 = distinct !DILexicalBlock(scope: !24, file: !3, line: 14, column: 5)
!49 = !DILocation(line: 14, column: 10, scope: !48)
!50 = !DILocation(line: 14, column: 17, scope: !51)
!51 = distinct !DILexicalBlock(scope: !48, file: !3, line: 14, column: 5)
!52 = !DILocation(line: 14, column: 21, scope: !51)
!53 = !DILocation(line: 14, column: 19, scope: !51, atomGroup: 7, atomRank: 1)
!54 = !DILocation(line: 14, column: 5, scope: !48, atomGroup: 8, atomRank: 1)
!55 = !DILocation(line: 14, column: 5, scope: !48, atomGroup: 10, atomRank: 1)
!56 = !DILocation(line: 14, column: 25, scope: !51)
!57 = !DILocation(line: 14, column: 25, scope: !51, atomGroup: 9, atomRank: 2)
!58 = !DILocation(line: 14, column: 25, scope: !51, atomGroup: 9, atomRank: 1)
!59 = !DILocation(line: 14, column: 5, scope: !51)
!60 = distinct !{!60, !61, !62, !63}
!61 = !DILocation(line: 14, column: 5, scope: !48)
!62 = !DILocation(line: 15, column: 7, scope: !48)
!63 = !{!"llvm.loop.unroll.disable"}
!64 = !DILocation(line: 16, column: 3, scope: !25)
!65 = !DILocation(line: 16, column: 3, scope: !24, atomGroup: 12, atomRank: 1)
!66 = !DILocation(line: 12, column: 23, scope: !25)
!67 = !DILocation(line: 12, column: 23, scope: !25, atomGroup: 11, atomRank: 2)
!68 = !DILocation(line: 12, column: 23, scope: !25, atomGroup: 11, atomRank: 1)
!69 = !DILocation(line: 12, column: 3, scope: !25)
!70 = distinct !{!70, !71, !72, !63}
!71 = !DILocation(line: 12, column: 3, scope: !26)
!72 = !DILocation(line: 16, column: 3, scope: !26)
!73 = !DILocation(line: 18, column: 1, scope: !15)
!74 = !DILocation(line: 17, column: 3, scope: !15, atomGroup: 14, atomRank: 1)
!75 = !DISubprogram(name: "__VERIFIER_nondet_uint", scope: !3, file: !3, line: 8, type: !76, flags: DIFlagPrototyped, spFlags: DISPFlagOptimized)
!76 = !DISubroutineType(types: !77)
!77 = !{!20}
