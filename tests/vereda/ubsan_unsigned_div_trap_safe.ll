; RUN: --property no-overflow
; EXPECT: ^VERIFICATION SUCCESSFUL$
; 100u / d with -fsanitize=integer-divide-by-zero -fsanitize-trap=all: an
; unsigned division cannot overflow, so its trap is a division by zero.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define dso_local range(i32 0, 2) i32 @main() local_unnamed_addr #0 {
  %1 = tail call i32 @__VERIFIER_nondet_uint() #3
  %2 = icmp eq i32 %1, 0, !nosanitize !9
  br i1 %2, label %3, label %4, !prof !10, !nosanitize !9

3:                                                ; preds = %0
  tail call void @llvm.ubsantrap(i8 3) #4, !nosanitize !9
  unreachable, !nosanitize !9

4:                                                ; preds = %0
  %5 = udiv i32 100, %1
  %6 = icmp eq i32 %5, 3
  %7 = zext i1 %6 to i32
  ret i32 %7
}

declare i32 @__VERIFIER_nondet_uint() local_unnamed_addr #1

declare void @llvm.ubsantrap(i8 immarg) #2

attributes #0 = { nounwind uwtable "tune-cpu"="generic" }
attributes #1 = { "tune-cpu"="generic" }
attributes #2 = { cold noreturn nounwind memory(inaccessiblemem: write) }
attributes #3 = { nounwind }
attributes #4 = { noreturn nounwind }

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
