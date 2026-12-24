; An i1 field that nothing wrote holds the same value at each read.
; EXPECT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
declare void @reach_error()
define i32 @main() {
  %a = alloca {i1, i32}
  %v = load i1, ptr %a
  %u = load i1, ptr %a
  %x = icmp eq i1 %v, %u
  br i1 %x, label %done, label %error
error:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}
