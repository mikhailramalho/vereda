; RUN: --multi-property --ub-float-cast-overflow-check
; EXPECT: FAILED +\[main\.assertion\.1\].*floating-point conversion out of range
; EXPECT-NOT: main\.assertion\.2
; EXPECT: ^VERIFICATION FAILED$
; Clang's check of the cast keeps only its lower bound, as the program's own
; x < 3 implies the upper one. The two prove the cast, whose failure is
; reported once.
; int main(void) {
;   float x = nondet; int s = nondet, n = nondet;
;   if (!(x < 3.0f) || s < 0 || s > 3 || n < 0 || n > 4) return 0;
;   return (int)x + (s << n) == 3;
; }
; at -O2 with -fsanitize=float-cast-overflow,shift.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@.src = private unnamed_addr constant [13 x i8] c"cast_false.c\00", align 1
@0 = private unnamed_addr constant { i16, i16, [8 x i8] } { i16 1, i16 32, [8 x i8] c"'float'\00" }
@1 = private unnamed_addr constant { i16, i16, [6 x i8] } { i16 0, i16 11, [6 x i8] c"'int'\00" }
@2 = private unnamed_addr global { { ptr, i32, i32 }, ptr, ptr } { { ptr, i32, i32 } { ptr @.src, i32 8, i32 10 }, ptr @0, ptr @1 }

define dso_local range(i32 0, 2) i32 @main() local_unnamed_addr #0 {
  %1 = tail call float @__VERIFIER_nondet_float() #3
  %2 = tail call i32 @__VERIFIER_nondet_int() #3
  %3 = tail call i32 @__VERIFIER_nondet_int() #3
  %4 = fcmp uge float %1, 3.000000e+00
  %5 = icmp ugt i32 %2, 3
  %6 = select i1 %4, i1 true, i1 %5
  %7 = icmp ugt i32 %3, 4
  %8 = select i1 %6, i1 true, i1 %7
  br i1 %8, label %20, label %9

9:                                                ; preds = %0
  %10 = fcmp ogt float %1, f0xCF000001, !nosanitize !9
  br i1 %10, label %14, label %11, !prof !10, !nosanitize !9

11:                                               ; preds = %9
  %12 = bitcast float %1 to i32, !nosanitize !9
  %13 = zext i32 %12 to i64, !nosanitize !9
  tail call void @__ubsan_handle_float_cast_overflow_abort(ptr nonnull @2, i64 %13) #4, !nosanitize !9
  unreachable, !nosanitize !9

14:                                               ; preds = %9
  %15 = fptosi float %1 to i32
  %16 = shl nuw nsw i32 %2, %3
  %17 = add nsw i32 %16, %15
  %18 = icmp eq i32 %17, 3
  %19 = zext i1 %18 to i32
  br label %20

20:                                               ; preds = %0, %14
  %21 = phi i32 [ %19, %14 ], [ 0, %0 ]
  ret i32 %21
}

declare float @__VERIFIER_nondet_float() local_unnamed_addr #1

declare i32 @__VERIFIER_nondet_int() local_unnamed_addr #1

declare void @__ubsan_handle_float_cast_overflow_abort(ptr, i64) local_unnamed_addr #2

attributes #0 = { nounwind uwtable "tune-cpu"="generic" }
attributes #1 = { "tune-cpu"="generic" }
attributes #2 = { noreturn nounwind uwtable }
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
