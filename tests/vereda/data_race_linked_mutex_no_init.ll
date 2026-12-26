; A renamed C11 object needs initialization even without a C11 model call.
; RUN: -m32 --property-file %S/properties/no-data-race.prp
; RUN: -m64 --property-file %S/properties/no-data-race.prp
; EXPECT-NOT: Static race check
; EXPECT: ^UNKNOWN$
%union.mtx_t.123 = type { i64, [32 x i8] }
@lock = global %union.mtx_t.123 zeroinitializer, align 8
@shared = global i32 0
declare i32 @pthread_mutex_lock(ptr)
declare i32 @pthread_mutex_unlock(ptr)
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
define ptr @worker(ptr %p) {
  call i32 @pthread_mutex_lock(ptr @lock)
  store i32 1, ptr @shared
  call i32 @pthread_mutex_unlock(ptr @lock)
  ret ptr null
}
define i32 @main() {
  %t = alloca i64
  call i32 @pthread_create(ptr %t, ptr null, ptr @worker, ptr null)
  call i32 @pthread_mutex_lock(ptr @lock)
  store i32 2, ptr @shared
  call i32 @pthread_mutex_unlock(ptr @lock)
  ret i32 0
}
