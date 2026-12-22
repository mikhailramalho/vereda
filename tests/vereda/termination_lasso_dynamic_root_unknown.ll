; From #1750
; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The pointer slot can also select an object too small for the mask.
; The input audit must run before dead instructions disappear.
@a = global [3 x i32] zeroinitializer, align 4
@cursor = global ptr @a, align 8
@small = global i8 0, align 1
define i32 @main() {
entry:
  br label %loop
loop:
  %n = phi i32 [ 0, %entry ], [ %next, %loop ]
  %i = and i32 %n, 3
  %p = getelementptr inbounds i8, ptr @a, i32 %i
  %base = load ptr, ptr @cursor
  %q = getelementptr inbounds i8, ptr %base, i32 %i
  %x = load i8, ptr %q
  store ptr @small, ptr @cursor, align 8
  %inc = add i32 %n, 1
  %next = and i32 %inc, 3
  br label %loop
}
