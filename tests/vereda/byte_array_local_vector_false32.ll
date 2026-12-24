; Bytes read whole as a vector are no scalar local either.
; RUN:
; EXPECT: ^VERIFICATION FAILED$
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
declare void @reach_error()
define i32 @main() {
  %a = alloca [16 x i8], align 16
  %v = load <4 x i32>, ptr %a, align 16
  %e = extractelement <4 x i32> %v, i32 2
  %x = icmp eq i32 %e, 5
  br i1 %x, label %error, label %done
error:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}
