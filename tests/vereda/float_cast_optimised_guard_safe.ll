; RUN: --multi-property --ub-float-cast-overflow-check
; EXPECT: ^VERIFICATION SUCCESSFUL$
; The program's own comparisons imply all of clang's check, which is gone.
; int main(void) {
;   float x = nondet; int s = nondet, n = nondet;
;   if (!(x > -3.0f && x < 3.0f) || s < 0 || s > 3 || n < 0 || n > 4) return 0;
;   return (int)x + (s << n) == 3;
; }
; at -O2 with -fsanitize=float-cast-overflow,shift.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define dso_local range(i32 0, 2) i32 @main() local_unnamed_addr #0 {
  %1 = tail call float @__VERIFIER_nondet_float() #3
  %2 = tail call i32 @__VERIFIER_nondet_int() #3
  %3 = tail call i32 @__VERIFIER_nondet_int() #3
  %4 = tail call float @llvm.fabs.f32(float %1)
  %5 = fcmp uge float %4, 3.000000e+00
  %6 = icmp ugt i32 %2, 3
  %7 = select i1 %5, i1 true, i1 %6
  %8 = icmp ugt i32 %3, 4
  %9 = select i1 %7, i1 true, i1 %8
  br i1 %9, label %16, label %10

10:                                               ; preds = %0
  %11 = fptosi float %1 to i32
  %12 = shl nuw nsw i32 %2, %3
  %13 = add nsw i32 %12, %11
  %14 = icmp eq i32 %13, 3
  %15 = zext i1 %14 to i32
  br label %16

16:                                               ; preds = %0, %10
  %17 = phi i32 [ %15, %10 ], [ 0, %0 ]
  ret i32 %17
}

declare float @__VERIFIER_nondet_float() local_unnamed_addr #1

declare i32 @__VERIFIER_nondet_int() local_unnamed_addr #1

declare float @llvm.fabs.f32(float) #2

attributes #0 = { nounwind uwtable "tune-cpu"="generic" }
attributes #1 = { "tune-cpu"="generic" }
attributes #2 = { nocallback nocreateundeforpoison nofree nosync nounwind speculatable willreturn memory(none) }
attributes #3 = { nounwind }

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
