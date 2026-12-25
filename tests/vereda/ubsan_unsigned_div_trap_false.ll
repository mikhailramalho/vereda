; RUN: --property no-overflow
; EXPECT: FAILED.*arithmetic overflow on division$
; EXPECT: ^VERIFICATION FAILED$
; int unused = a / b; return c / d == 3; with unsigned c and d, at -O2 with
; -fsanitize=integer-divide-by-zero,signed-integer-overflow
; -fsanitize-trap=all. The signed division is gone but its trap is not, and
; the unsigned division after it does not make that trap one by zero.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define dso_local range(i32 0, 2) i32 @main() local_unnamed_addr #0 {
  %1 = tail call i32 @__VERIFIER_nondet_int() #3
  %2 = tail call i32 @__VERIFIER_nondet_int() #3
  %3 = tail call i32 @__VERIFIER_nondet_uint() #3
  %4 = tail call i32 @__VERIFIER_nondet_uint() #3
  %5 = icmp ne i32 %2, 0, !nosanitize !9
  %6 = icmp ne i32 %1, -2147483648, !nosanitize !9
  %7 = icmp ne i32 %2, -1, !nosanitize !9
  %8 = or i1 %6, %7, !nosanitize !9
  %9 = and i1 %5, %8, !nosanitize !9
  br i1 %9, label %11, label %10, !prof !10, !nosanitize !9

10:                                               ; preds = %0
  tail call void @llvm.ubsantrap(i8 3) #4, !nosanitize !9
  unreachable, !nosanitize !9

11:                                               ; preds = %0
  %12 = icmp eq i32 %4, 0, !nosanitize !9
  br i1 %12, label %13, label %14, !prof !11, !nosanitize !9

13:                                               ; preds = %11
  tail call void @llvm.ubsantrap(i8 3) #4, !nosanitize !9
  unreachable, !nosanitize !9

14:                                               ; preds = %11
  %15 = udiv i32 %3, %4
  %16 = icmp eq i32 %15, 3
  %17 = zext i1 %16 to i32
  ret i32 %17
}

declare i32 @__VERIFIER_nondet_int() local_unnamed_addr #1

declare i32 @__VERIFIER_nondet_uint() local_unnamed_addr #1

declare void @llvm.ubsantrap(i8 immarg) #2

attributes #0 = { nounwind uwtable "tune-cpu"="generic" }
attributes #1 = { "tune-cpu"="generic" }
attributes #2 = { cold noreturn nounwind memory(inaccessiblemem: write) }
attributes #3 = { nounwind }
attributes #4 = { nomerge noreturn nounwind }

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
!10 = !{!"branch_weights", i32 1048575, i32 1}
!11 = !{!"branch_weights", i32 1, i32 1048575}
