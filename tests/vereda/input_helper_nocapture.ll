; Byte input writes memory without retaining the buffer pointer's identity.
; RUN: --dump-ir-only
; EXPECT: declare void @__vereda_input_memory\(ptr captures\(none\), i64\)
; EXPECT: define void @fill\(ptr captures\(none\) %p, i64 %n\)
; EXPECT: declare void @retain\(ptr\)
; EXPECT: define void @capture\(ptr %p\)

target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"
@escaped = global ptr null

declare void @__vereda_input_memory(ptr, i64)
declare void @retain(ptr)

define void @fill(ptr %p, i64 %n) {
  call void @__vereda_input_memory(ptr %p, i64 %n)
  ret void
}
define void @capture(ptr %p) {
  store ptr %p, ptr @escaped
  call void @retain(ptr %p)
  ret void
}
define i32 @main() {
  %p = alloca [8 x i8]
  call void @fill(ptr %p, i64 8)
  call void @capture(ptr %p)
  ret i32 0
}
