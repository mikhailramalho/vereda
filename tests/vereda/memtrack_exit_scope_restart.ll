; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; Starting a new lifetime restores the active slot as a root.
declare ptr @malloc(i64)
declare void @free(ptr)
declare void @exit(i32) noreturn
declare i1 @__VERIFIER_nondet_bool()
declare void @llvm.lifetime.start.p0(ptr captures(none))
declare void @llvm.lifetime.end.p0(ptr captures(none))
define i32 @main() {
  %slot = alloca ptr
  call void @llvm.lifetime.start.p0(ptr %slot)
  %a = call ptr @malloc(i64 4)
  store volatile ptr %a, ptr %slot
  call void @free(ptr %a)
  call void @llvm.lifetime.end.p0(ptr %slot)
  call void @llvm.lifetime.start.p0(ptr %slot)
  %b = call ptr @malloc(i64 4)
  store volatile ptr %b, ptr %slot
  call void @exit(i32 0)
  unreachable
}
