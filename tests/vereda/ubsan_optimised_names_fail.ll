; RUN: --multi-property
; EXPECT: FAILED.*floating-point conversion out of range of signedbv on typecast$
; EXPECT: FAILED.*undefined behavior on shift operation shl$
; EXPECT: ^VERIFICATION FAILED$
; return (int)x + (s << n) == 3; at -O2 with
; -fsanitize=float-cast-overflow,shift -fsanitize-trap=all. The cast moved
; past the check of the shift, whose own arithmetic is not marked as clang's.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define dso_local range(i32 0, 2) i32 @main() local_unnamed_addr #0 {
  %1 = tail call float @__VERIFIER_nondet_float() #3
  %2 = tail call i32 @__VERIFIER_nondet_int() #3
  %3 = tail call i32 @__VERIFIER_nondet_int() #3
  %4 = fcmp ogt float %1, f0xCF000001, !nosanitize !9
  %5 = fcmp olt float %1, f0x4F000000, !nosanitize !9
  %6 = and i1 %4, %5, !nosanitize !9
  br i1 %6, label %8, label %7, !prof !10, !nosanitize !9

7:                                                ; preds = %0
  tail call void @llvm.ubsantrap(i8 5) #4, !nosanitize !9
  unreachable, !nosanitize !9

8:                                                ; preds = %0
  %9 = icmp ult i32 %3, 32
  %10 = sub nuw nsw i32 31, %3
  %11 = lshr i32 %2, %10
  %12 = icmp eq i32 %11, 0
  %13 = select i1 %9, i1 %12, i1 false
  br i1 %13, label %15, label %14, !prof !10, !nosanitize !9

14:                                               ; preds = %8
  tail call void @llvm.ubsantrap(i8 20) #4, !nosanitize !9
  unreachable, !nosanitize !9

15:                                               ; preds = %8
  %16 = fptosi float %1 to i32
  %17 = shl i32 %2, %3
  %18 = add nsw i32 %17, %16
  %19 = icmp eq i32 %18, 3
  %20 = zext i1 %19 to i32
  ret i32 %20
}

declare float @__VERIFIER_nondet_float() local_unnamed_addr #1

declare i32 @__VERIFIER_nondet_int() local_unnamed_addr #1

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
