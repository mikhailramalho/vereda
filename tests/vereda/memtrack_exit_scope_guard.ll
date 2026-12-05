; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; Only the ended scope frees p; the other path keeps its stack root.
declare ptr @malloc(i64)
declare void @free(ptr)
declare void @exit(i32) noreturn
declare i1 @__VERIFIER_nondet_bool()
declare void @llvm.lifetime.start.p0(ptr captures(none))
declare void @llvm.lifetime.end.p0(ptr captures(none))
define i32 @main() {
  %slot = alloca ptr
  call void @llvm.lifetime.start.p0(ptr %slot)
  %p = call ptr @malloc(i64 4)
  store volatile ptr %p, ptr %slot
  %end = call i1 @__VERIFIER_nondet_bool()
  br i1 %end, label %ended, label %kept
ended:
  call void @free(ptr %p)
  call void @llvm.lifetime.end.p0(ptr %slot)
  br label %done
kept:
  br label %done
done:
  call void @exit(i32 0)
  unreachable
}
