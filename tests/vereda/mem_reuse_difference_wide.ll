; RUN: -m32 --dump-ir-only
; EXPECT: vereda.address-compares
; A wider subtraction can distinguish a wrapping pointer addition.
target datalayout = "e-p:32:32-i64:64-n8:16:32-S128"
target triple = "i386-unknown-linux-gnu"
@result = global i64 0

define i32 @main(i32 %argc, ptr %p) {
  %q = getelementptr i8, ptr %p, i32 32
  %a = ptrtoint ptr %q to i64
  %b = ptrtoint ptr %p to i64
  %delta = sub i64 %a, %b
  store volatile i64 %delta, ptr @result
  ret i32 0
}
