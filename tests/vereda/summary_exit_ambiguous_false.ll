; RUN: --property unreach-call --max-k-step 1
; EXPECT-NOT: Summarised
; EXPECT: ^VERIFICATION FAILED$
; The right arm can exit early and leave the final cell unwritten.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
@a = global [1000 x i32] zeroinitializer
declare void @reach_error()
declare i1 @__VERIFIER_nondet_bool()
define i32 @main() {
entry:
  %other = call i1 @__VERIFIER_nondet_bool()
  br label %header
header:
  %i = phi i32 [ 0, %entry ], [ %inc, %back ]
  br label %body
body:
  %p = getelementptr [1000 x i32], ptr @a, i32 0, i32 %i
  store i32 42, ptr %p
  %inc = add i32 %i, 1
  %stop = icmp eq i32 %inc, 1000
  br i1 %stop, label %left, label %right
left:
  br i1 %other, label %left1, label %left2
left1:
  br label %join
left2:
  br label %join
right:
  %choice = select i1 %other, i32 12, i32 19
  br label %join
join:
  %tag = phi i32 [ 12, %left1 ], [ 14, %left2 ], [ %choice, %right ]
  %test = and i32 %tag, 16
  switch i32 %test, label %invalid [i32 0, label %done i32 16, label %back]
back:
  br label %header
done:
  %last = load i32, ptr getelementptr ([1000 x i32], ptr @a, i32 0, i32 999)
  %bad = icmp ne i32 %last, 42
  br i1 %bad, label %fail, label %exit
fail:
  call void @reach_error()
  br label %exit
exit:
  ret i32 0
invalid:
  unreachable
}
