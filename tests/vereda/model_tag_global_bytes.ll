; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; A pointer representation in byte storage is a root, as for LeakSanitizer (#2428).
@bytes = global [8 x i8] zeroinitializer, align 8
declare ptr @malloc(i64)
define i32 @main() {
  %p = call ptr @malloc(i64 4)
  store ptr %p, ptr @bytes
  ret i32 0
}
