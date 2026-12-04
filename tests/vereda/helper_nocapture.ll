; Internal helpers do not retain provenance; ordinary calls still may.
; RUN: --dump-ir-only
; EXPECT: declare void @__vereda_havoc\(ptr captures\(none\)\)
; EXPECT: declare void @__vereda_check_free\(ptr captures\(none\)\)
; EXPECT: define void @overwrite\(ptr captures\(none\) %p\)
; EXPECT: define void @validate\(ptr captures\(none\) %p\)
; EXPECT: declare void @retain\(ptr\)
; EXPECT: define void @capture\(ptr %p\)

target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"
@escaped = global ptr null

declare void @__vereda_havoc(ptr)
declare void @__vereda_check_free(ptr)
declare void @retain(ptr)

define void @overwrite(ptr %p) {
  call void @__vereda_havoc(ptr %p)
  ret void
}
define void @validate(ptr %p) {
  call void @__vereda_check_free(ptr %p)
  ret void
}
define void @capture(ptr %p) {
  store ptr %p, ptr @escaped
  call void @retain(ptr %p)
  ret void
}
define i32 @main() {
  %p = alloca [8 x i8]
  call void @overwrite(ptr %p)
  call void @validate(ptr null)
  call void @capture(ptr %p)
  ret i32 0
}
