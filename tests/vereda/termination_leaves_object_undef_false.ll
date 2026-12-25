; RUN: -m64 --property termination --max-k-step 1
; EXPECT-NOT: ^TRUE$
; Each use of undef may be another value, so every read can hit the array.
@bytes = global [4 x i8] zeroinitializer
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %next, %loop ]
  %k = add i64 %i, undef
  %p = getelementptr i8, ptr @bytes, i64 %k
  %value = load i8, ptr %p
  %next = add i64 %i, 1
  %go = icmp eq i8 %value, 0
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
