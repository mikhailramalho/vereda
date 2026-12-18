; RUN: --property-file %S/properties/no-data-race.prp
; EXPECT: ^FALSE_DATARACE$
; The final element read by a whole array load races with a scalar store.
@a = global [3 x i32] zeroinitializer
@t = global i64 0
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_join(i64, ptr)
define ptr @worker(ptr %arg) {
  store i32 7, ptr getelementptr ([3 x i32], ptr @a, i32 0, i32 2)
  ret ptr null
}
define i32 @main() {
  %c = call i32 @pthread_create(ptr @t, ptr null, ptr @worker, ptr null)
  %a = load [3 x i32], ptr @a
  %id = load i64, ptr @t
  %j = call i32 @pthread_join(i64 %id, ptr null)
  ret i32 0
}
