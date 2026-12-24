; As data_race_rules_index_stale_false.ll, with the index and the old test both
; phis of the loop header.
; RUN: --property no-data-race
; EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i128:128-f64:32:64-f80:32-n8:16:32-S128"
target triple = "i386-pc-linux-gnu"

@s = global [4 x { i32, i32, i32 }] zeroinitializer, align 4

declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i32, ptr)
declare i32 @__VERIFIER_nondet_ulong()
declare void @abort() noreturn

define void @check(i32 %c) {
  %no = icmp eq i32 %c, 0
  br i1 %no, label %bad, label %good
bad:
  call void @abort()
  unreachable
good:
  ret void
}

define ptr @w(ptr %arg) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %check.done ]
  %ok = phi i32 [ 0, %entry ], [ %small, %check.done ]
  %more = call i32 @__VERIFIER_nondet_ulong()
  %stop = icmp eq i32 %more, 0
  br i1 %stop, label %end, label %body
body:
  %pick = call i32 @__VERIFIER_nondet_ulong()
  %old = icmp eq i32 %pick, 0
  br i1 %old, label %merge, label %fresh
fresh:
  %now = icmp ult i32 %i, 4
  %now.int = zext i1 %now to i32
  br label %merge
merge:
  %c = phi i32 [ %ok, %body ], [ %now.int, %fresh ]
  call void @check(i32 %c)
  br label %check.done
check.done:
  %x = getelementptr [4 x { i32, i32, i32 }], ptr @s, i32 0, i32 %i
  store i32 1, ptr %x, align 4
  %test = icmp ult i32 %i, 4
  %small = zext i1 %test to i32
  %next = call i32 @__VERIFIER_nondet_ulong()
  br label %loop
end:
  ret ptr null
}

define ptr @v(ptr %arg) {
  store i32 1, ptr getelementptr (i8, ptr @s, i32 4), align 4
  ret ptr null
}

define i32 @main() {
  %t = alloca i32
  %u = alloca i32
  %1 = call i32 @pthread_create(ptr %t, ptr null, ptr @w, ptr null)
  %2 = call i32 @pthread_create(ptr %u, ptr null, ptr @v, ptr null)
  %3 = load i32, ptr %t
  %4 = call i32 @pthread_join(i32 %3, ptr null)
  %5 = load i32, ptr %u
  %6 = call i32 @pthread_join(i32 %5, ptr null)
  ret i32 0
}
