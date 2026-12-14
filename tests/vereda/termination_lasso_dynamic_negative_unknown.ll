; From #1750
; EXPECT: ^FALSE_TERMINATION$
; EXPECT-NOT: ^TRUE$
; RUN: -m32 --property termination --unwind 6
; RUN: -m64 --property termination --unwind 6
; GEP sign-extends the two-bit index. Values 2 and 3 go backwards.
; The input audit must run before dead instructions disappear.
@a = global [3 x i32] zeroinitializer, align 4
define i32 @main() {
entry:
  br label %loop
loop:
  %n = phi i32 [ 0, %entry ], [ %next, %loop ]
  %i = and i32 %n, 3
  %short = trunc i32 %i to i2
  %p = getelementptr inbounds i8, ptr @a, i2 %short
  %inc = add i32 %n, 1
  %next = and i32 %inc, 3
  br label %loop
}

; Vereda: unmet EXPECT: ^FALSE_TERMINATION$
; MODE: FUTURE
; Vereda: verdict FAILED
