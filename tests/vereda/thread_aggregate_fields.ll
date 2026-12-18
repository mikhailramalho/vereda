; EXPECT: ^VERIFICATION SUCCESSFUL$
; A padded struct containing a pointer and an array crosses a join.
%record = type { i8, ptr, [2 x i32] }
@result = global %record zeroinitializer
@target = global i32 17
@t = global i64 0
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)
declare void @__VERIFIER_assert(i32)
define ptr @worker(ptr %arg) {
  store %record { i8 5, ptr @target, [2 x i32] [i32 1, i32 2] }, ptr @result
  ret ptr null
}
define i32 @main() {
  %c = call i32 @pthread_create(ptr @t, ptr null, ptr @worker, ptr null)
  %id = load i64, ptr @t
  %j = call i32 @pthread_join(i64 %id, ptr null)
  %r = load %record, ptr @result
  %p = extractvalue %record %r, 1
  %v = extractvalue %record %r, 2, 1
  %same = icmp eq ptr %p, @target
  %ok = icmp eq i32 %v, 2
  %both = and i1 %same, %ok
  %check = zext i1 %both to i32
  call void @__VERIFIER_assert(i32 %check)
  ret i32 0
}
