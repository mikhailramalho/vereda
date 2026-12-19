; RUN: --property-file %S/properties/valid-memsafety.prp
; EXPECT: ^FALSE_DEREF$
; An incoming model tag must not exempt a program global.
@buf = global [2 x i8] zeroinitializer, !vereda.linked.model !0
!0 = !{}
define i32 @main() {
  %p = getelementptr i8, ptr @buf, i64 2
  %v = load volatile i8, ptr %p
  ret i32 0
}
