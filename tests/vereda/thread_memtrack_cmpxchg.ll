; RUN: --property-file %S/properties/valid-memsafety.prp
; EXPECT: ^VERIFICATION SUCCESSFUL$
; The worker may be suspended while the packed {ptr, i1} result is live.
@t = global i64 0
@slot = global ptr null
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare ptr @malloc(i64)
declare void @free(ptr)
define ptr @worker(ptr %arg) {
  %p = call ptr @malloc(i64 8)
  store atomic ptr %p, ptr @slot seq_cst, align 8
  %result = cmpxchg ptr @slot, ptr %p, ptr null seq_cst seq_cst
  %old = extractvalue {ptr, i1} %result, 0
  call void @free(ptr %old)
  ret ptr null
}
define i32 @main() {
  %c = call i32 @pthread_create(ptr @t, ptr null, ptr @worker, ptr null)
  ret i32 0
}
