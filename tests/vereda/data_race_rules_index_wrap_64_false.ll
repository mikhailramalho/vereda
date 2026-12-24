; An index times twelve wraps, as this address arithmetic allows, and lands on
; the field that the other thread writes.
; RUN: --property no-data-race
; EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@s = global [4 x { i32, i32, i32 }] zeroinitializer, align 4

declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)
declare i64 @__VERIFIER_nondet_ulong()
declare void @abort() noreturn

define ptr @w(ptr %arg) {
  %i = call i64 @__VERIFIER_nondet_ulong()
  %bytes = mul i64 %i, 12
  %out = icmp ugt i64 %bytes, 36
  br i1 %out, label %stop, label %go
stop:
  call void @abort()
  unreachable
go:
  %x = getelementptr [4 x { i32, i32, i32 }], ptr @s, i64 0, i64 %i
  store i32 1, ptr %x, align 4
  ret ptr null
}

define ptr @v(ptr %arg) {
  store i32 1, ptr getelementptr (i8, ptr @s, i64 4), align 4
  ret ptr null
}

define i32 @main() {
  %t = alloca i64
  %u = alloca i64
  %1 = call i32 @pthread_create(ptr %t, ptr null, ptr @w, ptr null)
  %2 = call i32 @pthread_create(ptr %u, ptr null, ptr @v, ptr null)
  %3 = load i64, ptr %t
  %4 = call i32 @pthread_join(i64 %3, ptr null)
  %5 = load i64, ptr %u
  %6 = call i32 @pthread_join(i64 %5, ptr null)
  ret i32 0
}
