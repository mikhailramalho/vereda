; EXPECT: ^VERIFICATION UNKNOWN:.*$
%union.pthread_attr_t = type { [7 x i64] }
declare i32 @pthread_attr_init(ptr)
declare i32 @pthread_attr_destroy(ptr)
declare i32 @pthread_attr_getstacksize(ptr, ptr)
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)
define ptr @worker(ptr %arg) {
  ret ptr null
}
define i32 @main() {
  %attr = alloca %union.pthread_attr_t
  %other = alloca %union.pthread_attr_t
  %thread = alloca i64
  %i = call i32 @pthread_attr_init(ptr %attr)
  %d = call i32 @pthread_attr_getstacksize(ptr %attr, ptr %attr)
  %c = call i32 @pthread_create(ptr %thread, ptr %attr, ptr @worker, ptr null)
  ret i32 0
}
