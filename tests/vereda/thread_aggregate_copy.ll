; RUN: --unwind 4
; EXPECT: ^VERIFICATION SUCCESSFUL$
; An intrinsic must still copy bytes if the input defines a no-op memcpy.
@dest = global [2 x i8] zeroinitializer
@src = constant [2 x i8] c"ab"
@t = global i64 0
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)
declare void @__VERIFIER_assert(i32)
declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1 immarg)
define ptr @memcpy(ptr %dst, ptr %src, i64 %n) {
  ret ptr %dst
}
define ptr @worker(ptr %arg) {
  call void @llvm.memcpy.p0.p0.i64(ptr @dest, ptr @src, i64 2, i1 false)
  ret ptr null
}
define i32 @main() {
  %c = call i32 @pthread_create(ptr @t, ptr null, ptr @worker, ptr null)
  %id = load i64, ptr @t
  %j = call i32 @pthread_join(i64 %id, ptr null)
  %b = load i8, ptr getelementptr ([2 x i8], ptr @dest, i32 0, i32 1)
  %ok = icmp eq i8 %b, 98
  %check = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %check)
  ret i32 0
}
