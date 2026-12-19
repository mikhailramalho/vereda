; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; A pointer slot still keeps the allocation alive.
@bytes = global ptr null, align 8
declare ptr @malloc(i64)
define i32 @main() {
  %p = call ptr @malloc(i64 4)
  store ptr %p, ptr @bytes
  ret i32 0
}
