; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The maximum offset is aligned, but offsets 1 through 3 are not.
; The input audit must run before dead instructions disappear.
@a = global [3 x i32] zeroinitializer, align 4
define i32 @main() {
entry:
  br label %loop
loop:
  %n = phi i32 [ 0, %entry ], [ %next, %loop ]
  %i = and i32 %n, 3
  %p = getelementptr inbounds i8, ptr getelementptr (i8, ptr @a, i32 1), i32 %i
  %x = load i32, ptr %p, align 4
  %inc = add i32 %n, 1
  %next = and i32 %inc, 3
  br label %loop
}
