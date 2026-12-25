; An i1 field that nothing wrote holds any value.
; EXPECT: ^VERIFICATION FAILED$
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
declare void @reach_error()
define i32 @main() {
  %a = alloca {i1, i32}
  %v = load i1, ptr %a
  %x = icmp eq i1 %v, true
  br i1 %x, label %error, label %done
error:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}
