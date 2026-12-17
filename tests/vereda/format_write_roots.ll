; RUN: --dump-ir-only
; EXPECT: call .*@printf\(.*captures\(none\).* !vereda.write.roots
; EXPECT: !\{ptr @stdout\}
; EXPECT-NOT: call .*@scanf\(.* !vereda.write.roots
; EXPECT-NOT: call .*@opaque\(.* !vereda.write.roots
; The loader supplies the hidden stream. Allocating conversions and
; contracts supplied by the input cannot bound the writes.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@stdout = global ptr null
@count = constant [3 x i8] c"%n\00"
@allocate = constant [4 x i8] c"%ms\00"

declare i32 @printf(ptr, ...)
declare i32 @scanf(ptr, ...)
declare void @opaque()

define i32 @main() {
  %stream = load volatile ptr, ptr @stdout
  %n = alloca i32
  %s = alloca ptr
  call i32 (ptr, ...) @printf(ptr @count, ptr %n)
  call i32 (ptr, ...) @scanf(ptr @allocate, ptr %s)
  call void @opaque(), !vereda.write.roots !0
  ret i32 0
}

!0 = !{}
