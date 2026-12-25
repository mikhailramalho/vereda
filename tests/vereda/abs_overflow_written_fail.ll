; EXPECT: FAILED +\[main\.arithmetic-overflow\.1\].*arithmetic overflow on neg$
; EXPECT: ^VERIFICATION FAILED$
; int m = -x, y = x < 0 ? m : x; at -O2 with
; -fsanitize=signed-integer-overflow: the code of abs, but the select is the
; program's, so the overflow is one of its negation.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define dso_local range(i32 0, 2) i32 @main() local_unnamed_addr #0 {
  %1 = tail call i32 @__VERIFIER_nondet_int() #4
  %2 = tail call { i32, i1 } @llvm.ssub.with.overflow.i32(i32 0, i32 %1), !nosanitize !9
  %3 = extractvalue { i32, i1 } %2, 1, !nosanitize !9
  br i1 %3, label %4, label %5, !prof !10, !nosanitize !9

4:                                                ; preds = %0
  tail call void @llvm.ubsantrap(i8 13) #5, !nosanitize !9
  unreachable, !nosanitize !9

5:                                                ; preds = %0
  %6 = extractvalue { i32, i1 } %2, 0, !nosanitize !9
  %7 = icmp slt i32 %1, 0
  %8 = select i1 %7, i32 %6, i32 %1
  %9 = icmp eq i32 %8, 7
  %10 = zext i1 %9 to i32
  ret i32 %10
}

declare i32 @__VERIFIER_nondet_int() local_unnamed_addr #1

declare { i32, i1 } @llvm.ssub.with.overflow.i32(i32, i32) #2

declare void @llvm.ubsantrap(i8 immarg) #3

attributes #0 = { nounwind uwtable "tune-cpu"="generic" }
attributes #1 = { "tune-cpu"="generic" }
attributes #2 = { mustprogress nocallback nocreateundeforpoison nofree nosync nounwind speculatable willreturn memory(none) }
attributes #3 = { cold noreturn nounwind memory(inaccessiblemem: write) }
attributes #4 = { nounwind }
attributes #5 = { noreturn nounwind }

!llvm.module.flags = !{!0, !1, !2}
!llvm.errno.tbaa = !{!4}

!0 = !{i32 8, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"uwtable", i32 2}
!3 = !{!"clang"}
!4 = !{!5, !6, i64 0}
!5 = !{!"__libc_errno", !6, i64 0}
!6 = !{!"int", !7, i64 0}
!7 = !{!"omnipotent char", !8, i64 0}
!8 = !{!"Simple C/C++ TBAA"}
!9 = !{}
!10 = !{!"branch_weights", i32 1, i32 1048575}
