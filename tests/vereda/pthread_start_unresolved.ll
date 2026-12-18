; EXPECT: ^VERIFICATION UNKNOWN
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i1 @__VERIFIER_nondet_bool()
define ptr @worker(ptr %arg) {
  ret ptr null
}
define i32 @main() {
  %thread = alloca i64
  %choice = call i1 @__VERIFIER_nondet_bool()
  %start = select i1 %choice, ptr @worker, ptr null
  %c = call i32 @pthread_create(ptr %thread, ptr null, ptr %start, ptr null)
  ret i32 0
}
