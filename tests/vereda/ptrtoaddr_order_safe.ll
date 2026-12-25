; RUN: --unwind 2
; EXPECT: ^VERIFICATION SUCCESSFUL$
; Two live objects never overlap, whichever cast reads their addresses.
target triple = "x86_64-unknown-linux-gnu"

define i32 @main() {
  %x = alloca i32, align 4
  %y = alloca i32, align 4
  %a = ptrtoaddr ptr %x to i64
  %b = ptrtoaddr ptr %y to i64
  %xy = sub i64 %a, %b
  %yx = sub i64 %b, %a
  %over = icmp ult i64 %xy, 4
  %under = icmp ult i64 %yx, 4
  %bad = or i1 %over, %under
  br i1 %bad, label %error, label %done

error:
  call void @reach_error()
  unreachable

done:
  ret i32 0
}

declare void @reach_error()
