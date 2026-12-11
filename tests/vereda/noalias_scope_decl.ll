; llvm.experimental.noalias.scope.decl only names a scope for !noalias
; metadata, which inlining leaves in optimised code (the Rust standard
; library's); it does nothing when executed.
; RUN: --unwind 1
; EXPECT: ^VERIFICATION SUCCESSFUL$
declare void @llvm.experimental.noalias.scope.decl(metadata)

define i32 @main() {
  %p = alloca i32
  call void @llvm.experimental.noalias.scope.decl(metadata !0)
  store i32 1, ptr %p, !noalias !0
  %v = load i32, ptr %p
  %ok = icmp eq i32 %v, 1
  br i1 %ok, label %done, label %bad
bad:
  call void @abort()
  unreachable
done:
  ret i32 0
}

declare void @abort()

!0 = !{!1}
!1 = distinct !{!1, !2, !"main: %p"}
!2 = distinct !{!2, !"main"}
