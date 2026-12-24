; Bytes read whole as a struct are no scalar local: an i1 part that nothing
; wrote is still an unknown value, so the branch may be taken.
; RUN:
; EXPECT: ^VERIFICATION FAILED$
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
declare void @reach_error()
define i32 @main() {
  %a = alloca [8 x i8], align 4
  %v = load {i1, i32}, ptr %a, align 4
  %x = extractvalue {i1, i32} %v, 0
  br i1 %x, label %error, label %done
error:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}
