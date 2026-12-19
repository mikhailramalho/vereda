; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^FALSE_MEMTRACK$
; A pointer representation in byte storage is not a pointer root.
@bytes = global [8 x i8] zeroinitializer, align 8
declare ptr @malloc(i64)
define i32 @main() {
  %p = call ptr @malloc(i64 4)
  store ptr %p, ptr @bytes
  ret i32 0
}
