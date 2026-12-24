; A bfloat that nothing wrote holds any value.
; EXPECT: ^VERIFICATION FAILED$
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
declare void @reach_error()
define i32 @main() {
  %a = alloca bfloat
  %v = load bfloat, ptr %a
  %b = bitcast bfloat %v to i16
  %x = icmp eq i16 %b, 5
  br i1 %x, label %error, label %done
error:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}
