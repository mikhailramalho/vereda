; RUN: --unwind 2
; EXPECT: ^VERIFICATION FAILED$
; Nothing orders the addresses of two objects, whichever cast reads them.
target triple = "x86_64-unknown-linux-gnu"

define i32 @main() {
  %x = alloca i32, align 4
  %y = alloca i32, align 4
  %a = ptrtoaddr ptr %x to i64
  %b = ptrtoaddr ptr %y to i64
  %bad = icmp ugt i64 %a, %b
  br i1 %bad, label %error, label %done

error:
  call void @reach_error()
  unreachable

done:
  ret i32 0
}

declare void @reach_error()
