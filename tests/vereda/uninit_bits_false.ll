; A vector of i1 that nothing wrote holds any value.
; EXPECT: ^VERIFICATION FAILED$
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
declare void @reach_error()
define i32 @main() {
  %a = alloca <8 x i1>
  %v = load <8 x i1>, ptr %a
  %e = extractelement <8 x i1> %v, i32 3
  %x = icmp eq i1 %e, true
  br i1 %x, label %error, label %done
error:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}
