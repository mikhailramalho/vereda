; The object-size query neither retains a pointer nor exposes its address.
; Propagate that fact to callers without changing unrelated calls.
; RUN: --dump-ir-only
; EXPECT: declare i64 @__vereda_object_size\(ptr captures\(none\)\)
; EXPECT: define i64 @remaining\(ptr captures\(none\) %p\)
; EXPECT: declare void @retain\(ptr\)

target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"
@bytes = private constant [8 x i8] c"example\00"
declare i64 @__vereda_object_size(ptr)
declare void @retain(ptr)

define i64 @remaining(ptr %p) {
  %n = call i64 @__vereda_object_size(ptr %p)
  ret i64 %n
}

define i32 @main() {
  %n = call i64 @remaining(ptr @bytes)
  call void @retain(ptr null)
  ret i32 0
}
