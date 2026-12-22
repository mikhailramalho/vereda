; From #1750
; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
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
